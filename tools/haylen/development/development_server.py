import contextlib
import dataclasses
import hashlib
import http.server
import json
import os
import posixpath
import threading
import urllib.parse
import zipfile
from collections.abc import Collection, Iterable, Mapping
from pathlib import Path
from typing import BinaryIO

from haylen.content.asset_ids import AssetIds
from haylen.content.content_tool import ContentTool
from haylen.content.imported_models import ImportedModels
from haylen.content.model_tool import ModelTool
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.errors.development_error import DevelopmentError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.shader_error import ShaderError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.development.debug_relay import DebugRelay
from haylen.development.development_client import DevelopmentClient
from haylen.development.development_record import DevelopmentRecord
from haylen.development.source_import import SourceImport
from haylen.development.source_save import SourceSave
from haylen.development.websocket import WebSocket
from haylen.model.package_layout import PackageLayout
from haylen.model.selected_sdk import SelectedSdk
from haylen.pipeline.tool_assets import ToolAssets
from haylen.resolution.app_package import AppPackage
from haylen.shaders.app_shaders import AppShaders


class DevelopmentServer:
    """Watches the package of an app in development and pushes every file the developer saves, in the app folder and in the folders of its plugins, to every connected app, as a JSON message of the batch followed by the bytes of each file. A connection needs the token of the run, the shaders compile again as their sources change, and an app that connects late catches up: a fresh app gets the files that changed since the package it loaded was made, an app of an earlier run of the server gets every file, and an app that only lost its connection gets what changed since the package was made again. The server writes the material graphs that an app saves into the folder of the app, and carries the developer console, the GPU captures and the debugger between the terminal, the editor and the apps."""

    PATH = "/haylen/development"
    # The path that asks the connected apps for a GPU capture, which `haylen app capture` reaches from another terminal through the record of the run.
    GPU_CAPTURE_PATH = "/haylen/development/gpu-capture"
    # How long the apps take to answer a line of the developer console, and to end a GPU capture once they started it, since a capture tool takes seconds to write a capture of many frames.
    CONSOLE_ANSWER_SECONDS = 10
    GPU_CAPTURE_SECONDS = 120
    # The largest file the server pushes, which is the largest message the WebSocket of the engine accepts by default.
    MAX_FILE = 16 * 1024 * 1024
    SETTLE_SECONDS = 0.05
    WATCH_SECONDS = 0.5
    # The app and the server that plays beside it have a server of their own each, which write the imported files of one app, so one of them imports at a time.
    IMPORTS = threading.Lock()
    BACKUP_SUFFIXES = (".swp", ".swo", ".swx", ".tmp", ".bak", ".orig")

    def __init__(
        self,
        context: ToolingContext,
        layout: PackageLayout,
        manifest: Mapping[str, str],
        content_tool: ContentTool,
        model_tool: ModelTool,
        sdk: SelectedSdk | None = None,
        assets: ToolAssets | None = None,
        environment: Mapping[str, str] | None = None,
    ) -> None:
        self.context = context
        # The development environment of the plugins, whose variables the app of the run takes, or none for a player that downloads the package.
        self.environment = dict(environment or {})
        # The importers, compilers and asset processors of the tool extensions of the plugins of the product, or none for a player that downloads the package.
        self.assets = assets
        # The content tool of this machine, which reads the features of 3D of the app that its shaders of 3D follow.
        self.content_tool = content_tool
        # The model tool of this machine, which prepares the assets that the developer saves by the profiles of `haylen.json`.
        self.model_tool = model_tool
        # The SDK of the target of the app, whose shader tool of a port the shaders that the server compiles take, or none for a player that downloads the package.
        self.sdk = sdk
        self.terminal = context.terminal
        self.folder = layout.folder
        self.layout = layout
        self.layout_stamp = self.manifest_stamp()
        self.layout_problem = ""
        self.manifest = dict(manifest)
        # The files that this machine did not let the server read, such as one that an editor on Windows still holds, which count as changed until the server reads them, and the steps of the watcher that such a file stops with the sentence that the terminal showed once.
        self.unreadable: set[str] = set()
        self.stopped_steps: dict[SourceImport, str] = {}
        self.session = os.urandom(8).hex()
        # A token of hexadecimal digits, which a person also types on the remote of a TV.
        self.token = os.urandom(6).hex()
        self.revision = 0
        # Whether the last compilation of the shaders failed, so the next one that passes tells the apps to resume.
        self.shaders_failed = False
        # The first failure of the last compilation of the shaders, as the path, the line and the message that the apps receive, or none when every shader compiled.
        self.shader_failure: dict | None = None
        # The sources that the apps asked to save and the watcher has not written yet, and the written ones whose apps wait for the compilation that takes them.
        self.saves: list[SourceSave] = []
        self.written: list[SourceSave] = []
        self.clients: list[DevelopmentClient] = []
        # The revision of the last reload report of each app, so a report of an earlier revision that arrives late never prints over a newer one.
        self.reported: dict[DevelopmentClient, int] = {}
        self.lock = threading.Lock()
        # The watcher and a reload that the developer asks for scan the package in turn, since a scan replaces the snapshot it compares with.
        self.scanning = threading.Lock()
        # The folders and extensions of the files that count besides those of every package, the code of the language of the app and the files of its reload handlers, which the app sends with its hello and whenever they change.
        self.rules: list[tuple[str, str]] = []
        self.files = self.received_files()
        # The steps of each pass of the watcher, in the order in which they run, since a later one reads what an earlier one wrote.
        self.extension_import = SourceImport(context.clock, self.extension_stamp, self.convert_sources)
        self.shader_import = SourceImport(context.clock, AppShaders.source_stamp, self.compile_shaders)
        self.model_import = SourceImport(context.clock, ImportedModels.source_stamp, self.import_models)
        self.asset_import = SourceImport(context.clock, PreparedAssets.source_stamp, self.prepare_assets)
        self.id_import = SourceImport(context.clock, AssetIds.source_stamp, self.join_ids)
        self.lines = 0
        # The commands of the developer console of the apps, which the console of the terminal completes from and lists.
        self.commands: list[dict] = []
        self.debugger: DebugRelay | None = None
        # The answers that a GPU capture waits for: the results of its console line by the id of the line, and the capture reports by app while a capture waits for them.
        self.answers = threading.Condition()
        self.awaited: dict[int, list[tuple[DevelopmentClient, dict]]] = {}
        self.gpu_reports: dict[DevelopmentClient, dict] | None = None
        self.capturing = threading.Lock()
        self.record: Path | None = None
        self.stopped = threading.Event()

    @staticmethod
    def hash_files(files: Mapping[str, Path]) -> dict[str, str]:
        """Hashes files by their package paths, without the ones that went away since they were listed."""
        found = {}
        for path, file in files.items():
            with contextlib.suppress(FileNotFoundError):
                found[path] = hashlib.sha256(file.read_bytes()).hexdigest()
        return found

    @staticmethod
    def folder_manifest(folder: Path) -> dict[str, str]:
        """Hashes the files of a package folder as a build ships it."""
        files = {path.relative_to(folder).as_posix(): path for path in sorted(folder.rglob("*")) if path.is_file()}
        return DevelopmentServer.hash_files(files)

    @staticmethod
    def archive_manifest(archive: Path) -> dict[str, str]:
        """Hashes the files of the zip of a package."""
        with zipfile.ZipFile(archive) as opened:
            return {name: hashlib.sha256(opened.read(name)).hexdigest() for name in opened.namelist()}

    @staticmethod
    def watched(path: str) -> bool:
        """Tells whether a package path is one that hot reload applies, in every app, by the same rule as the engine: `haylen.json`, the index of the ids of the assets, a file under `content`, and the manifest and the content of a plugin, none of them hidden or a backup."""
        parts = path.split("/")
        if DevelopmentServer.ignored(path):
            return False
        if path in (PackageLayout.MANIFEST, PackageLayout.ASSET_IDS) or (parts[0] == "content" and len(parts) > 1):
            return True
        if len(parts) < 3 or parts[0] != "plugins":
            return False
        if parts[2:] == [PackageLayout.PLUGIN_MANIFEST]:
            return True
        return parts[2] == PackageLayout.CONTENT and len(parts) > 3

    @staticmethod
    def ignored(path: str) -> bool:
        """Tells whether a package path is hidden or a backup, such as the swap file of an editor, which never counts."""
        parts = path.split("/")
        return any(part.startswith((".", "#")) or part.endswith("~") for part in parts) or path.endswith(DevelopmentServer.BACKUP_SUFFIXES)

    @staticmethod
    def matches(rule: tuple[str, str], path: str) -> bool:
        """Tells whether the folder and the extension of a rule of the app name a package path that is not hidden or a backup, by the same rule as the engine."""
        folder, extension = rule
        inside = not folder or path.startswith(f"{folder}/")
        return inside and (not extension or posixpath.splitext(path)[1] == extension) and not DevelopmentServer.ignored(path)

    @staticmethod
    def watches(rules: Iterable[tuple[str, str]], path: str) -> bool:
        """Tells whether a package path is one that hot reload applies or that a rule of the app names."""
        return DevelopmentServer.watched(path) or any(DevelopmentServer.matches(rule, path) for rule in rules)

    @staticmethod
    def read_rules(message: Mapping[str, object]) -> list[tuple[str, str]]:
        """Reads the folders and extensions of the rules that an app sent, leaving out what is not a rule."""
        rules = message.get("rules")
        if not isinstance(rules, list):
            return []
        found = [(rule.get("folder"), rule.get("extension")) for rule in rules if isinstance(rule, dict)]
        return [(folder, extension) for folder, extension in found if isinstance(folder, str) and isinstance(extension, str) and (folder or extension)]

    def take_rules(self, message: Mapping[str, object]) -> None:
        """Watches the files that the rules of the app name from now on, where the next scan also reports those that changed before the rules came."""
        with self.scanning:
            self.rules = DevelopmentServer.read_rules(message)

    def received_files(self) -> dict[str, tuple[int, int]]:
        """Records the files as the app of the run received them. A file that no rule names yet and that changed since the package was made has no stamp, so it counts once a rule names it, while an app that says hello catches up with the others."""
        files = self.snapshot()
        unwatched = DevelopmentServer.hash_files({path: self.layout.to_disk(path) for path in files if path in self.manifest and not self.is_watched(path)})
        return {path: stamp for path, stamp in files.items() if path not in unwatched or self.manifest[path] == unwatched[path]}

    def is_watched(self, path: str) -> bool:
        """Tells whether the changes of a package path count for the app now."""
        return DevelopmentServer.watches(self.rules, path)

    @staticmethod
    def quoted(names: Iterable[str]) -> str:
        return ", ".join(f'"{name}"' for name in names)

    def start(self, host: str, port: int, debugger_port: int | None, *, recorded: bool = True) -> threading.Thread:
        """Starts what the server needs besides its connections: the debugger relay on its port, when the run offers one, the record of the run, which only the app that the developer follows takes when a server plays beside it, and the watcher of the package. It returns the thread of the watcher, which ends once the server closes. A debugger port that something else uses stops the start before anything else runs."""
        if debugger_port is not None:
            self.debugger = DebugRelay(self.layout, debugger_port, self.terminal)
            self.debugger.start()
        if recorded:
            self.record = DevelopmentRecord.write(self.folder, self.session, host, port, self.token)
        watcher = threading.Thread(target=self.watch, daemon=True)
        watcher.start()
        return watcher

    def close(self) -> None:
        self.stopped.set()
        if self.debugger is not None:
            self.debugger.close()
        if self.record is not None:
            self.record.unlink(missing_ok=True)

    def refresh_layout(self) -> None:
        """Reads the layout of the package again once `haylen.json` changed, so the plugins that the app lists while it runs are watched too, wherever they come from. While the plugins of `haylen.json` have a problem, which the terminal shows once, the server keeps watching the layout before it and reads the plugins again in every scan, since what is missing may lie outside `haylen.json`, such as the folder of a plugin that arrives later. It also keeps the layout while an editor that saves `haylen.json` holds no file there."""
        stamp = self.manifest_stamp()
        if stamp is None or (stamp == self.layout_stamp and not self.layout_problem):
            return
        self.context.clock.sleep(DevelopmentServer.SETTLE_SECONDS)
        if self.manifest_stamp() != stamp:
            return

        self.layout_stamp = stamp
        try:
            layout = AppPackage.read(self.context, self.folder, self.layout.profile)
        except HaylenError as error:
            if error.message != self.layout_problem:
                self.terminal.error(error.message, error.details)
            self.layout_problem = error.message
            return

        self.layout_problem = ""
        self.layout = dataclasses.replace(layout, processed=self.layout.processed, converted=self.layout.converted, platform=self.layout.platform)
        if self.debugger is not None:
            self.debugger.layout = self.layout

    def manifest_stamp(self) -> tuple[tuple[int, int], ...] | None:
        """The time and the size of `haylen.json` and of each `plugin.json` that the package carries as a copy with the values of environment variables, or none while a folder holds no such file."""
        copied = [
            plugin / PackageLayout.PLUGIN_MANIFEST for name, plugin in self.layout.plugins.items() if self.layout.plugin_manifests.get(name, plugin / PackageLayout.PLUGIN_MANIFEST).parent != plugin
        ]
        try:
            statuses = [path.stat() for path in (self.folder / PackageLayout.MANIFEST, *copied)]
        except FileNotFoundError:
            return None
        return tuple((status.st_mtime_ns, status.st_size) for status in statuses)

    def snapshot(self) -> dict[str, tuple[int, int]]:
        """Records the time and size of every file of the package that is not hidden or a backup. A file that goes away while the package is listed, such as the scratch file of an editor, is no file of the snapshot."""
        found: dict[str, tuple[int, int]] = {}
        for relative, path in self.layout.files().items():
            if DevelopmentServer.ignored(relative):
                continue
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                found[relative] = (status.st_mtime_ns, status.st_size)
        return found

    def scan(self) -> tuple[list[str], list[str]]:
        """Returns the watched files that changed and that went away since the last scan. The files that are still being written, and the ones that an editor only took away to write them again, keep their stamps for the next scan, and the files that no rule names keep theirs for the first scan with a rule that does."""
        self.refresh_layout()
        current = self.snapshot()
        changed = sorted(path for path, stamp in current.items() if (self.files.get(path) != stamp or path in self.unreadable) and self.is_watched(path))
        removed = sorted(path for path in self.files if path not in current and self.is_watched(path))

        if changed or removed:
            self.context.clock.sleep(DevelopmentServer.SETTLE_SECONDS)
            settled = self.snapshot()
            changed = [path for path in changed if settled.get(path) == current[path]]
            removed = [path for path in removed if path not in settled]

        for path in changed:
            self.files[path] = current[path]
        for path in removed:
            del self.files[path]
        return changed, removed

    def push(self) -> bool:
        """Scans the package and sends the connected apps what changed, and returns whether anything did."""
        with self.scanning:
            return self.push_changes()

    def push_changes(self) -> bool:
        changed, removed = self.scan()
        if changed or removed:
            self.broadcast(changed, removed)
        return bool(changed or removed)

    def read(self, path: str) -> bytes | None:
        """Reads a watched file by its package path, or returns nothing for one that went away and for one that this machine does not let the server read now, which the terminal shows once and the next scan tries again."""
        disk = self.layout.to_disk(path)
        try:
            content = disk.read_bytes()
        except FileNotFoundError:
            self.unreadable.discard(path)
            return None
        except OSError as error:
            if path not in self.unreadable:
                self.terminal.error(f"The file `{Repository.shown(disk)}` could not be read: {error.strerror}. The running app takes it once the development server can read it.")
            self.unreadable.add(path)
            return None
        self.unreadable.discard(path)
        return content

    def batch(self, changed: list[str], removed: list[str]) -> tuple[dict, list[bytes]]:
        """Reads the files of a batch, leaving out the files that are larger than the engine accepts, which the developer then ships with the build, the files that the server cannot read now, which the next scan names again, and the files that went away since the scan, which the next scan names as removed."""
        files: list[dict] = []
        contents: list[bytes] = []
        for path in changed:
            content = self.read(path)
            if content is None:
                continue
            if len(content) > DevelopmentServer.MAX_FILE:
                self.terminal.error(
                    f"The file `{Repository.shown(self.layout.to_disk(path))}` is larger than the {DevelopmentServer.MAX_FILE} bytes that the development server pushes, so the running app keeps its old version until the app runs again."
                )
                continue
            files.append({"path": path, "size": len(content)})
            contents.append(content)
        return {"type": "files", "session": self.session, "revision": self.revision, "files": files, "removed": removed}, contents

    def catch_up(self, hello: Mapping[str, object]) -> tuple[dict, list[bytes]] | None:
        """Returns the batch that brings an app that just connected up to date, or nothing when it is up to date."""
        if hello.get("session") == self.session and hello.get("revision") == self.revision:
            return None
        contents = {path: self.read(path) for path in self.files if self.is_watched(path)}
        current = {path: hashlib.sha256(content).hexdigest() for path, content in contents.items() if content is not None}
        if hello.get("session") not in ("", self.session):
            return self.batch(sorted(current), [])

        changed = sorted(path for path, digest in current.items() if self.manifest.get(path) != digest)
        removed = sorted(path for path in self.manifest if path not in current and path not in self.unreadable and self.is_watched(path))
        return self.batch(changed, removed)

    def broadcast(self, changed: list[str], removed: list[str]) -> None:
        """Sends the connected apps a batch of the files that the server could read, and nothing when that leaves the batch empty."""
        message, contents = self.batch(changed, removed)
        if not message["files"] and not removed:
            return
        with self.lock:
            self.revision += 1
            message["revision"] = self.revision
            clients = list(self.clients)

        for client in clients:
            if not client.send_batch(message, contents):
                self.drop(client)
        apps = "app" if len(clients) == 1 else "apps"
        sent = [*(file["path"] for file in message["files"]), *removed]
        self.terminal.info(f"Sent {DevelopmentServer.quoted(sent)} to {len(clients)} connected {apps}.")

    def drop(self, client: DevelopmentClient) -> None:
        with self.lock:
            if client in self.clients:
                self.clients.remove(client)
            self.reported.pop(client, None)
        if self.debugger is not None:
            self.debugger.app_left(client)

    def watch(self) -> None:
        """Runs a pass of the watcher twice a second until the server closes."""
        while not self.stopped.wait(DevelopmentServer.WATCH_SECONDS):
            self.update()

    def run_step(self, step: SourceImport) -> bool:
        """Runs one step of a pass and returns whether its work asks the apps to resume. A step that stops at a file which this machine does not let it read or write now shows the file once, runs again in the next pass and keeps no other step and no saved file waiting."""
        try:
            resumes = step.update(self.layout)
        except OSError as error:
            named = f"the file `{Repository.shown(Path(error.filename))}`" if error.filename else "a file of the app"
            problem = f"The development server could not read or write {named}: {error.strerror}. It tries again until it can."
            if self.stopped_steps.get(step) != problem:
                self.terminal.error(problem)
            self.stopped_steps[step] = problem
            return False
        self.stopped_steps.pop(step, None)
        return resumes

    def update(self) -> None:
        """Runs one pass of the watcher. It runs the tool extensions of the plugins on the files that they take, compiles the shaders, converts the models of other formats, prepares the assets of the profiles of `haylen.json` and joins the ids of the assets, each step only once its files changed, and pushes what the developer saved with what the steps wrote, the compiled packages, the converted models, the prepared assets, the index of the ids and the files of the extensions."""
        with DevelopmentServer.IMPORTS:
            if self.assets is not None:
                self.run_step(self.extension_import)
            self.write_saves()
            recovered = self.run_step(self.shader_import)
            self.run_step(self.model_import)
            self.run_step(self.asset_import)
            self.run_step(self.id_import)
        self.push()
        self.answer_saves()

        # The apps resume once they hold the packages that compiled again.
        if recovered:
            self.send_all(json.dumps({"type": "shadersCompiled"}).encode())

    def shaders(self) -> AppShaders:
        """The compilation of the shaders with the features of 3D that `haylen.json` holds now."""
        return AppShaders(self.context, self.content_tool.shader_features(self.folder), self.sdk)

    def compile_shaders(self) -> bool:
        """Compiles the shaders and material graphs whose sources changed, shows the apps the file and line of one that does not compile, and returns whether every shader compiled after a compilation that failed."""
        try:
            self.shaders().update(self.layout)
        except ShaderError as error:
            self.fail_shaders(error, {"path": error.path, "line": error.line, "message": error.problem})
            return False
        except HaylenError as error:
            self.fail_shaders(error, {"path": "content/shaders", "line": 0, "message": error.message})
            return False
        recovered = self.shaders_failed
        self.shaders_failed = False
        self.shader_failure = None
        return recovered

    def fail_shaders(self, error: HaylenError, failure: dict) -> None:
        """Shows a compilation that failed in the terminal and in the apps, besides the app that saved the source itself, whose save answers with the failure."""
        self.terminal.error(error.message, error.details)
        self.shaders_failed = True
        self.shader_failure = failure
        savers = [save.client for save in self.written if save.path == failure["path"]]
        self.send_all(json.dumps({"type": "shaderError", **failure}).encode(), savers)

    def write_saves(self) -> None:
        """Writes the sources that the apps asked to save into the folder of the app, and answers at once the ones that it refuses or cannot write."""
        with self.lock:
            saves, self.saves = self.saves, []
        for save in saves:
            try:
                save.write(self.folder)
            except HaylenError as error:
                self.answer(save, {"refused": error.message})
                continue
            self.written.append(save)
            self.terminal.info(f"An app saved `{Repository.shown(self.folder / save.path)}`.")

    def answer_saves(self) -> None:
        """Answers the saves whose sources the last compilation took, once the apps hold what it wrote."""
        if not self.written or self.shader_import.imported != AppShaders.source_stamp(self.layout):
            return
        answered, self.written = self.written, []
        for save in answered:
            self.answer(save, {} if self.shader_failure is None else {"failure": self.shader_failure})

    def answer(self, save: SourceSave, result: Mapping[str, object]) -> None:
        if not save.client.send(WebSocket.TEXT, json.dumps({"type": "sourceSaved", "id": save.number, **result}).encode()):
            self.drop(save.client)

    def extension_stamp(self, layout: PackageLayout) -> str:
        return self.assets.source_stamp(layout) if self.assets is not None else ""

    def convert_sources(self) -> None:
        try:
            self.assets.update(self.layout)
        except HaylenError as error:
            self.terminal.error(error.message, error.details)

    def import_models(self) -> None:
        try:
            ImportedModels(self.context).update(self.layout)
        except HaylenError as error:
            self.terminal.error(error.message, error.details)

    def prepare_assets(self) -> None:
        try:
            PreparedAssets(self.context, self.model_tool, self.shaders()).update(self.layout)
        except HaylenError as error:
            self.terminal.error(error.message, error.details)

    def join_ids(self) -> None:
        try:
            AssetIds.update(self.layout)
        except HaylenError as error:
            self.terminal.error(error.message, error.details)

    def reload(self) -> None:
        """Scans the package at once and sends what changed, for a save that the watcher has not seen yet."""
        if not self.push():
            self.terminal.info("Nothing changed since the last files the apps received.")

    def restart(self) -> None:
        """Asks every connected app to start again from its package with a fresh Lua state."""
        if self.send_all(json.dumps({"type": "restart"}).encode()) == 0:
            self.terminal.warning("No app is connected to the development server, so no app restarted.")
            return
        self.terminal.info("Restarting the app.")

    @staticmethod
    def capture_failed(capture: Mapping[str, object]) -> str:
        """Says why the GPU capture of an app failed, with the reason that the app gave when it gave one."""
        reason = str(capture.get("error") or "").strip()
        if not reason:
            return "The GPU capture of the app failed, and the app gave no reason."
        return f"The GPU capture of the app failed. {reason}"

    def report(self, client: DevelopmentClient, message: Mapping[str, object]) -> None:
        """Prints what a batch did in an app, or the GPU capture that it ended, which a capture that waits for the app receives too."""
        if "gpuCapture" in message:
            capture = message["gpuCapture"] if isinstance(message["gpuCapture"], dict) else {}
            if capture.get("ok"):
                self.terminal.success(DevelopmentServer.capture_written(capture))
            else:
                self.terminal.error(DevelopmentServer.capture_failed(capture))
            with self.answers:
                if self.gpu_reports is not None:
                    self.gpu_reports[client] = capture
                    self.answers.notify_all()
            return

        if not self.is_current(client, message):
            return
        outcome = message.get("outcome")
        if outcome == "restart":
            self.terminal.info(f"The app restarts: {message.get('reason', '')}")
            return
        for rejection in message.get("rejected") or []:
            error = rejection.get("error") if isinstance(rejection, dict) else None
            reason = error.get("message", "") if isinstance(error, dict) else ""
            self.terminal.error(f'The app rejected "{rejection.get("path", "")}". {reason}'.strip())
        if outcome in ("applied", "partial"):
            self.print_applied(message)
        if outcome == "partial":
            self.terminal.warning(f"The app runs part of revision {message['revision']} until a fix of the rejected files is saved.")

    def is_current(self, client: DevelopmentClient, message: Mapping[str, object]) -> bool:
        """Tells whether a reload report belongs to this run of the server and to the newest revision that the app reported, so the report of an earlier run or a late report of an earlier revision is left out."""
        revision = message.get("revision")
        if message.get("session") != self.session or not isinstance(revision, int):
            return False
        with self.lock:
            if revision < self.reported.get(client, 0):
                return False
            self.reported[client] = revision
        return True

    def print_applied(self, message: Mapping[str, object]) -> None:
        if message.get("modules"):
            resumed = " and resumed" if message.get("resumed") else ""
            self.terminal.success(f"The app reloaded {DevelopmentServer.quoted(message['modules'])}{resumed} in {round(message.get('milliseconds', 0))} ms.")
        elif message.get("restored"):
            resumed = ", and the app resumed" if message.get("resumed") else ""
            self.terminal.success(f"The files {DevelopmentServer.quoted(message['restored'])} hold the code that runs again{resumed}.")
        elif message.get("assets"):
            self.terminal.success(f"The app reloaded the assets {DevelopmentServer.quoted(message['assets'])}.")

    @staticmethod
    def capture_written(capture: Mapping[str, object]) -> str:
        frames = capture.get("frames", 1)
        noun = "frame" if frames == 1 else "frames"
        return f'The app wrote the GPU capture of {frames} {noun} with "{capture.get("tool", "")}" to `{capture.get("path", "")}`.'

    def accept(self, handler: http.server.BaseHTTPRequestHandler) -> None:
        """Turns a request of the development path into a WebSocket and serves it until the app leaves. A request without the token of the run is refused."""
        query = urllib.parse.parse_qs(urllib.parse.urlsplit(handler.path).query)
        key = handler.headers.get("Sec-WebSocket-Key")
        if query.get("token") != [self.token] or key is None or handler.headers.get("Upgrade", "").lower() != "websocket":
            handler.send_error(403, "The development server needs the token of this run.")
            return

        # Browsers accept the upgrade only in an HTTP/1.1 status line, whatever version the server answers other requests with.
        upgrade = f"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {WebSocket.accept(key)}\r\n\r\n"
        handler.wfile.write(upgrade.encode())
        handler.wfile.flush()
        handler.close_connection = True
        client = DevelopmentClient(handler.wfile, handler.connection, self.context.clock)
        try:
            self.serve(client, handler.rfile)
        except OSError:
            pass
        except DevelopmentError as error:
            client.send(WebSocket.CLOSE, WebSocket.TOO_BIG.to_bytes(2, "big"))
            self.terminal.error(error.message)
        client.close()
        self.drop(client)
        if client.stalled:
            self.terminal.warning("An app stopped taking files, such as on a device that sleeps, so the development server let go of its connection. It gets every change once it connects again.")
            return
        self.terminal.info("An app left the development server.")

    def serve(self, client: DevelopmentClient, stream: BinaryIO) -> None:
        """Answers the frames of an app until it closes the connection or the connection ends, such as when the app stops or restarts."""
        message = b""
        while (frame := WebSocket.read_frame(stream)) is not None:
            final, opcode, payload = frame
            if opcode == WebSocket.CLOSE:
                client.send(WebSocket.CLOSE, payload[:2])
                break
            if opcode == WebSocket.PING:
                client.send(WebSocket.PONG, payload)
                continue

            message += payload
            WebSocket.check_size(len(message))
            if not final:
                continue
            text, message = message, b""
            try:
                received = json.loads(text)
            except ValueError:
                self.terminal.warning("An app sent the development server a message that is not JSON, which the server skips.")
                continue
            self.receive(client, received)

    def send_all(self, message: bytes, besides: Collection[DevelopmentClient] = ()) -> int:
        """Sends a text message to every connected app besides the ones given and returns how many it reached, dropping the apps whose connection ended."""
        with self.lock:
            clients = [client for client in self.clients if client not in besides]
        reached = 0
        for client in clients:
            if client.send(WebSocket.TEXT, message):
                reached += 1
            else:
                self.drop(client)
        return reached

    def send_line(self, line: str) -> int:
        """Sends a line of the developer console to every connected app, which runs it and answers with its result, and returns how many apps it reached."""
        with self.lock:
            self.lines += 1
            message = json.dumps({"type": "console", "id": self.lines, "line": line}).encode()
        reached = self.send_all(message)
        if reached == 0:
            self.terminal.warning("No app is connected to the development server, so the line ran nowhere.")
        return reached

    def request_commands(self) -> None:
        """Asks every connected app for the commands of its developer console, which it answers with a message of their names, how to type them, their help and the kinds of their arguments."""
        self.send_all(json.dumps({"type": "consoleCommands"}).encode())

    def capture_gpu(self, frames: int) -> list[dict]:
        """Asks every connected app for a GPU capture of its next frames through its developer console, and returns what each app answered: `{"ok": True, "path", "tool", "frames"}` once its capture ended, or `{"ok": False, "error"}`. Each wait has its bound, and an app that does not answer within it counts as failed."""
        if not self.capturing.acquire(blocking=False):
            raise DevelopmentError("Another GPU capture of the apps is running. Capture again once it ends.")
        try:
            with self.lock:
                self.lines += 1
                number = self.lines
            with self.answers:
                self.awaited[number] = []
                self.gpu_reports = {}

            line = json.dumps({"type": "console", "id": number, "line": f"gpuCapture {frames}"}).encode()
            reached = self.send_all(line)
            with self.answers:
                self.answers.wait_for(lambda: len(self.awaited[number]) >= reached, timeout=DevelopmentServer.CONSOLE_ANSWER_SECONDS)
                answers = self.awaited.pop(number)
                started = [client for client, answer in answers if answer.get("ok")]
                self.answers.wait_for(lambda: all(client in self.gpu_reports for client in started), timeout=DevelopmentServer.GPU_CAPTURE_SECONDS)
                reports, self.gpu_reports = self.gpu_reports, None
        finally:
            self.capturing.release()

        results = [{"ok": False, "error": str(answer.get("output", ""))} for _, answer in answers if not answer.get("ok")]
        silent = {"ok": False, "error": f"The app did not answer the developer console within {DevelopmentServer.CONSOLE_ANSWER_SECONDS} seconds."}
        results += [silent] * (reached - len(answers))
        unfinished = {"ok": False, "error": f"The app did not end its GPU capture within {DevelopmentServer.GPU_CAPTURE_SECONDS} seconds."}
        results += [reports.get(client, unfinished) for client in started]
        return results

    def answer_gpu_capture(self, handler: http.server.BaseHTTPRequestHandler) -> None:
        """Answers the request of `haylen app capture` with what every connected app captured, as JSON. A request without the token of the run is refused."""
        query = urllib.parse.parse_qs(urllib.parse.urlsplit(handler.path).query)
        if query.get("token") != [self.token]:
            DevelopmentServer.answer_json(handler, 403, {"error": "The development server needs the token of this run."})
            return

        try:
            request = json.loads(handler.rfile.read(int(handler.headers.get("Content-Length", 0))) or b"{}")
        except ValueError:
            request = None
        frames = request.get("frames", 1) if isinstance(request, dict) else None
        if not isinstance(frames, int) or isinstance(frames, bool) or frames < 1:
            DevelopmentServer.answer_json(handler, 400, {"error": "A GPU capture records a whole number of frames, at least 1."})
            return

        try:
            results = self.capture_gpu(frames)
        except DevelopmentError as error:
            DevelopmentServer.answer_json(handler, 409, {"error": error.message})
            return
        DevelopmentServer.answer_json(handler, 200, {"results": results})

    @staticmethod
    def answer_json(handler: http.server.BaseHTTPRequestHandler, status: int, value: Mapping[str, object]) -> None:
        body = json.dumps(value).encode()
        handler.send_response(status)
        handler.send_header("Content-Type", "application/json")
        handler.send_header("Content-Length", str(len(body)))
        handler.end_headers()
        handler.wfile.write(body)

    def receive(self, client: DevelopmentClient, message: Mapping[str, object]) -> None:
        kind = message.get("type")
        if kind == "debug":
            if self.debugger is not None:
                self.debugger.from_app(client, message.get("message"))
            return
        if kind == "report":
            self.report(client, message)
            return
        if kind == "consoleResult":
            self.console_result(client, message)
            return
        if kind == "consoleCommands":
            commands = message.get("commands")
            if isinstance(commands, list):
                self.commands = [command for command in commands if DevelopmentServer.is_command(command)]
            return
        if kind == "reloadRules":
            self.take_rules(message)
            return
        if kind == "saveSource":
            with self.lock:
                self.saves.append(SourceSave(client, message.get("id"), message.get("path"), message.get("text")))
            return
        if kind == "hello":
            self.welcome(client, message)

    @staticmethod
    def is_command(command: object) -> bool:
        """Tells whether a command that an app sent has its name, how to type it, its help and the kinds of its arguments."""
        if not isinstance(command, dict):
            return False
        return all(isinstance(command.get(key), str) for key in ("name", "usage", "help")) and isinstance(command.get("arguments"), list)

    def console_result(self, client: DevelopmentClient, message: Mapping[str, object]) -> None:
        output = str(message.get("output", ""))
        if not message.get("ok"):
            self.terminal.error(self.terminal.fit(output or "The line failed.", len("Error: ")))
        elif output:
            self.terminal.info(self.terminal.fit(output))
        with self.answers:
            if message.get("id") in self.awaited:
                self.awaited[message["id"]].append((client, dict(message)))
                self.answers.notify_all()

    def welcome(self, client: DevelopmentClient, hello: Mapping[str, object]) -> None:
        """Takes an app that said hello into the connected apps with its rules, brings it up to date and lets the editor debug it. The other apps hear of the changes that no scan saw yet first, so no later scan sends the new app what it caught up with here."""
        with self.scanning:
            self.rules = DevelopmentServer.read_rules(hello)
            self.push_changes()
            update = self.catch_up(hello)
            if update is not None and (update[0]["files"] or update[0]["removed"]):
                client.send_batch(*update)
            with self.lock:
                self.clients.append(client)
        self.terminal.info("An app connected to the development server.")
        if self.debugger is not None:
            self.debugger.app_connected(client)
