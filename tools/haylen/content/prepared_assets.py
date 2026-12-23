import contextlib
import hashlib
import json
import shutil
from pathlib import Path

from haylen.content.app_textures import AppTextures
from haylen.content.asset_task import AssetTask
from haylen.content.model_tool import ModelTool
from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout


class PreparedAssets:
    """Prepares the assets of a package with the model tool, as the profiles of `haylen.json` ask, into the folder `prepared/<platform>` of the build folder of the app, which the package carries in place of the files that the developer saved. An asset runs again only when it, its options or the model tool differ from what the record of the platform holds, or when its result is not the one that the record names, and a result that another platform of the app already holds is copied, so each platform encodes only what its formats change."""

    def __init__(self, context: ToolingContext, tool: ModelTool) -> None:
        self.context = context
        self.tool = tool
        self.textures = AppTextures(tool)

    @staticmethod
    def record_file(layout: PackageLayout) -> Path:
        """The record of the prepared assets of a platform, beside their folder: the digest of the inputs, the path and the digest of the result of each asset by its package path."""
        return layout.prepared.with_name(f"{layout.prepared.name}.json")

    @staticmethod
    def source_digest(layout: PackageLayout) -> str:
        """Hashes the name, the size and the time of the last change of `haylen.json` and of every file that a profile may name, which changes when one of them is saved without reading files that may take hundreds of megabytes twice a second."""
        hashed = hashlib.sha256()
        files = {PackageLayout.MANIFEST: layout.folder / PackageLayout.MANIFEST} | {path: source for path, source in layout.unprepared().items() if AppTextures.takes(path)}
        for name, path in files.items():
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                hashed.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()

    @staticmethod
    def file_digest(path: Path) -> str | None:
        if not path.is_file():
            return None
        with path.open("rb") as file:
            return hashlib.file_digest(file, "sha256").hexdigest()

    def update(self, layout: PackageLayout) -> list[str]:
        """Prepares the assets of the package whose results are out of date, removes the results of assets that are gone or that no profile names any more, and returns the package paths of the assets that ran."""
        tasks = self.textures.tasks(AppManifest.load(layout.folder, layout.profile), layout)
        PreparedAssets.check_outputs(tasks, layout)
        records = {file: PreparedAssets.read_record(file) for file in sorted(layout.prepared.parent.glob("*.json"))}
        own = PreparedAssets.record_file(layout)
        record = records.setdefault(own, {})
        tool = PreparedAssets.file_digest(self.tool.executable) if tasks else None
        ran = []
        for task in tasks:
            target = layout.prepared / task.output
            inputs = hashlib.sha256(json.dumps([tool, PreparedAssets.file_digest(task.source), task.output, task.options], sort_keys=True).encode()).hexdigest()
            if PreparedAssets.holds(record.get(task.path), inputs, layout.prepared):
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            made = PreparedAssets.made_elsewhere(records, task, inputs)
            if made is not None:
                shutil.copy2(made, target)
            else:
                task.work(target)
                self.context.terminal.success(f"Encoded `{Repository.shown(task.source)}` into `{Repository.shown(target)}`.")
                ran.append(task.path)
            # The record is written after every asset, so a preparation that stops goes on where it stopped.
            record[task.path] = {"inputs": inputs, "output": task.output, "digest": PreparedAssets.file_digest(target)}
            PreparedAssets.write_record(own, record)

        kept = {task.path: record[task.path] for task in tasks}
        Folders.keep_only(layout.prepared, {task.output for task in tasks})
        if kept != record:
            PreparedAssets.write_record(own, kept)
        return ran

    @staticmethod
    def check_outputs(tasks: list[AssetTask], layout: PackageLayout) -> None:
        """Stops for an asset whose result would take the package path of another file of the package, such as `sky.exr` beside a `sky.ktx2`."""
        files = layout.unprepared()
        for task in tasks:
            if task.output != task.path and task.output in files:
                raise BuildError(
                    f"The asset `{Repository.shown(task.source)}` becomes the file `{task.output}` of the package, which `{Repository.shown(files[task.output])}` takes too. Rename one of them, or delete the one that the app does not need."
                )

    @staticmethod
    def holds(entry: dict[str, str] | None, inputs: str, folder: Path) -> bool:
        """Whether an entry of a record describes the result of the inputs, which its folder still holds as the preparation wrote it."""
        return entry is not None and entry["inputs"] == inputs and PreparedAssets.file_digest(folder / entry["output"]) == entry["digest"]

    @staticmethod
    def made_elsewhere(records: dict[Path, dict[str, dict[str, str]]], task: AssetTask, inputs: str) -> Path | None:
        """The same result in the folder of another platform, or none when no platform holds it."""
        for file, record in records.items():
            if PreparedAssets.holds(record.get(task.path), inputs, file.with_suffix("")):
                return file.with_suffix("") / task.output
        return None

    @staticmethod
    def read_record(record_file: Path) -> dict[str, dict[str, str]]:
        """The record of a platform, empty when nothing was prepared for it yet or the record is damaged, so every asset runs again."""
        try:
            return json.loads(record_file.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return {}

    @staticmethod
    def write_record(record_file: Path, record: dict[str, dict[str, str]]) -> None:
        record_file.parent.mkdir(parents=True, exist_ok=True)
        record_file.write_text(json.dumps(record, indent=2, sort_keys=True) + "\n", encoding="utf-8")
