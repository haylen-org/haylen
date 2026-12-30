import json
import os
import shutil
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_reference import PluginReference
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_source import PluginSource


class AppPlugins:
    """Adds, updates, removes and lists the plugins of an app: it edits the `plugins` section of `haylen.json`, the copies in `plugins/<id>/` of the app and the pins of `haylen.lock`, and never writes anything else of the app."""

    IGNORED = shutil.ignore_patterns(".DS_Store", ".git", "build", ".gradle", ".cxx", ".kotlin")

    @dataclass(frozen=True)
    class Secret:
        """A secret parameter of a plugin with the environment variable that holds its value and whether the environment sets it, which never shows the value."""

        name: str
        variable: str
        required: bool
        set: bool

        def describe(self) -> dict[str, object]:
            return {"name": self.name, "variable": self.variable, "required": self.required, "set": self.set}

    @dataclass(frozen=True)
    class Status:
        """A plugin of an app with where it comes from, the problems that keep it from loading, its secret parameters and whether `haylen.json` lists it, since a folder under `plugins/` that it does not list reaches no build."""

        id: str
        version: str | None
        platforms: tuple[str, ...]
        source: str
        problems: tuple[str, ...]
        listed: bool
        secrets: tuple[AppPlugins.Secret, ...] = ()

        def describe(self) -> dict[str, object]:
            return {
                "id": self.id,
                "version": self.version,
                "platforms": list(self.platforms),
                "source": self.source,
                "problems": list(self.problems),
                "listed": self.listed,
                "secrets": [secret.describe() for secret in self.secrets],
            }

    def __init__(self, context: ToolingContext, folder: Path) -> None:
        self.context = context
        self.folder = folder
        self.lock = PluginLock.load(folder)
        self.source = PluginSource(folder, self.lock, context.process, context.terminal)

    @staticmethod
    def is_archive(value: str) -> bool:
        return value.lower().endswith(".zip")

    @staticmethod
    def is_repository(value: str) -> bool:
        return not AppPlugins.is_archive(value) and ("://" in value or value.startswith("git@") or value.endswith(".git"))

    def located(self, value: str) -> str:
        """Writes the address of a repository or an archive as it is, or its path relative to the app folder."""
        return value if PluginSource.REMOTE.fullmatch(value) else self.relative(Path(value).expanduser())

    def relative(self, path: Path) -> str:
        """Writes a path relative to the app folder, so the app and its plugins move together, unless the two share nothing but the root of the file system or lie on different drives."""
        folder = self.folder.resolve()
        target = path.resolve()
        if target.anchor != folder.anchor or os.path.commonpath([folder, target]) == folder.anchor:
            return target.as_posix()
        return Path(os.path.relpath(target, folder)).as_posix()

    def document(self) -> dict:
        AppManifest.load(self.folder, None, self.context.environment, complete=False)
        return json.loads((self.folder / AppManifest.FILE).read_text(encoding="utf-8"))

    def save(self, document: dict) -> None:
        AppManifest.write(self.folder, document)

    def add(self, plugin: str, ref: str | None, path: str | None, reference: bool) -> PluginManifest:
        """Copies a plugin folder, a folder of a git repository or a folder of a zip archive into `plugins/<id>/`, or with `reference` lists where it comes from, pinning a repository to its commit and an archive to its SHA-256 in `haylen.lock`. A required parameter gets an empty text for the developer to fill in."""
        repository = AppPlugins.is_repository(plugin)
        archive = AppPlugins.is_archive(plugin)
        if ref and not repository:
            raise InvalidOptionError('The option "--ref" picks a branch, tag or commit of a git repository, and a plugin folder or archive has none. Leave the option out for them.')
        if path and not repository and not archive:
            raise InvalidOptionError('The option "--path" names the plugin folder inside a git repository or an archive, and a plugin folder is neither. Name the plugin folder itself instead.')

        pin = None
        if repository:
            git = self.located(plugin)
            origin = {"git": git, **({"ref": ref} if ref else {}), **({"path": path} if path else {})}
            pin = self.source.resolve_commit(PluginReference.parse("pending", origin))
            source = PluginSource.inside(self.source.checkout(self.source.address(git), pin), path, 'The option "--path"')
        elif archive:
            origin = {"archive": self.located(plugin), **({"path": path} if path else {})}
            pin, unpacked = self.source.fetch_archive(origin["archive"])
            source = PluginSource.inside(unpacked, path, 'The option "--path"')
        else:
            source = Path(plugin).expanduser().resolve()
            origin = {"path": self.relative(source)}
        if not (source / PluginManifest.FILE).is_file():
            raise InvalidManifestError(
                f'The folder `{Repository.shown(source)}` is not a plugin, because it holds no "{PluginManifest.FILE}". Name the plugin folder inside a repository with "--path".'
            )
        manifest = PluginManifest.load(source, self.context.environment)

        document = self.document()
        listed = document.setdefault("plugins", {})
        before = listed.get(manifest.id, {})
        values = dict(before.get("parameters", {}))
        settings = {"settings": before["settings"]} if "settings" in before else {}
        copy = self.folder / "plugins" / manifest.id
        if reference and copy.exists() and copy.resolve() != source:
            Folders.remove(copy)
            self.context.terminal.info(f"Deleted the copy `{Repository.shown(copy)}`, since the app now references the plugin.")
        if not reference and source != copy.resolve():
            Folders.remove(copy)
            shutil.copytree(source, copy, symlinks=True, ignore=AppPlugins.IGNORED)

        # A required parameter whose default reads the environment needs no text of the app.
        for name, parameter in manifest.parameters.items():
            if name not in values and parameter.required and not parameter.has_default:
                values[name] = ""
        listed[manifest.id] = {**(origin if reference else {}), **({"parameters": values} if values else {}), **settings}
        self.save(document)
        lock = self.lock.without(manifest.id)
        if reference and repository:
            lock = lock.with_entry(manifest.id, origin["git"], ref or "HEAD", pin)
        if reference and archive:
            lock = lock.with_archive(manifest.id, origin["archive"], pin)
        lock.save()
        return manifest

    def update(self, identifier: str) -> Mapping[str, str]:
        """Pins a git plugin again to the commit that its branch or tag names now, or an archive to the SHA-256 of the file that its address or path holds now, and returns the entry of `haylen.lock`."""
        reference = next((entry for entry in AppManifest.load(self.folder, None, self.context.environment, complete=False).plugins if entry.id == identifier), None)
        if reference is not None and reference.archive is not None:
            sha256, _ = self.source.fetch_archive(reference.archive)
            lock = self.lock.with_archive(identifier, reference.archive, sha256)
        elif reference is not None and reference.git is not None:
            lock = self.lock.with_entry(identifier, reference.git, reference.ref or "HEAD", self.source.resolve_commit(reference))
        else:
            raise InvalidOptionError(f'The app `{Repository.shown(self.folder)}` has no plugin "{identifier}" from a git repository or an archive, which is what "haylen plugin update" pins.')
        lock.save()
        return lock.entries[identifier]

    def remove(self, identifier: str) -> None:
        document = self.document()
        listed = document.get("plugins", {})
        copy = self.folder / "plugins" / identifier
        if identifier not in listed and not copy.exists():
            raise InvalidOptionError(f'The app `{Repository.shown(self.folder)}` has no plugin "{identifier}". List its plugins with "haylen plugin list".')
        Folders.remove(copy)
        if copy.parent.is_dir() and not any(copy.parent.iterdir()):
            copy.parent.rmdir()
        if identifier in listed:
            del listed[identifier]
            if not listed:
                del document["plugins"]
            self.save(document)
        self.lock.without(identifier).save()

    def statuses(self) -> list[AppPlugins.Status]:
        """The plugins that `haylen.json` lists, in its order, then the folders under `plugins/` of the app that it does not list."""
        statuses = []
        references = AppManifest.load(self.folder, None, self.context.environment, complete=False).plugins
        for reference in references:
            where = reference.git or reference.archive or reference.path or f"plugins/{reference.id}"
            try:
                manifest = PluginManifest.load(self.source.folder(reference, Configuration.DEBUG), self.context.environment)
            except HaylenError as error:
                statuses.append(AppPlugins.Status(reference.id, None, (), where, (error.message,), True))
                continue
            secrets = AppPlugins.secrets(manifest, reference.parameters, self.context.environment)
            problems = [
                f'It needs a value for "{name}". {parameter.description}' for name, parameter in manifest.parameters.items() if parameter.required and not parameter.given(reference.parameters)
            ]
            problems += [
                f'It needs the environment variable "{secret.variable}", which holds the secret "{secret.name}". {manifest.parameters[secret.name].description}'
                for secret in secrets
                if secret.required and not secret.set
            ]
            statuses.append(AppPlugins.Status(reference.id, manifest.version.text, tuple(sorted(manifest.platforms)), where, tuple(problems), True, secrets))

        listed = {reference.id for reference in references}
        plugins = self.folder / "plugins"
        folders = sorted(path for path in plugins.iterdir() if path.is_dir() and path.name not in listed) if plugins.is_dir() else []
        for folder in folders:
            where = f"plugins/{folder.name}"
            try:
                manifest = PluginManifest.load(folder, self.context.environment)
            except HaylenError as error:
                statuses.append(AppPlugins.Status(folder.name, None, (), where, (error.message,), False))
                continue
            statuses.append(AppPlugins.Status(folder.name, manifest.version.text, tuple(sorted(manifest.platforms)), where, (), False, AppPlugins.secrets(manifest, {}, self.context.environment)))
        return statuses

    @staticmethod
    def secrets(manifest: PluginManifest, given: Mapping[str, object], environment: Mapping[str, str]) -> tuple[AppPlugins.Secret, ...]:
        """The secret parameters of a plugin whose variable `haylen.json` or their default names, each with whether the environment sets it, as the resolution reads it."""
        return tuple(
            AppPlugins.Secret(name, variable, parameter.required or name in given, bool(environment.get(variable)))
            for name, parameter in manifest.parameters.items()
            if parameter.secret and (variable := EnvironmentValues.whole(parameter.given(given))) is not None
        )
