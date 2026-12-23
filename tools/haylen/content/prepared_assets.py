import functools
import hashlib
import json
import shutil
from collections.abc import Callable, Mapping
from pathlib import Path

from haylen.content.app_models import AppModels
from haylen.content.app_textures import AppTextures
from haylen.content.asset_task import AssetTask
from haylen.content.model_tool import ModelTool
from haylen.core.errors.build_error import BuildError
from haylen.core.file_stamps import FileStamps
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.model.prepared_record import PreparedRecord
from haylen.shaders.app_shaders import AppShaders


class PreparedAssets:
    """Prepares the assets of a package with the model tool, as the profiles of `haylen.json` ask, into the folder `prepared/<platform>` of the build folder of the app, which the package carries in place of the files that the developer saved. An asset runs again only when it, its options or the model tool differ from what the record of the platform holds, or when its result is not the one that the record names, and a result that another platform of the app already holds is copied, so each platform encodes only what its formats change."""

    # The inputs that the record names for a result whose sources changed while it was made, which no asset has.
    UNKNOWN = ""

    def __init__(self, context: ToolingContext, tool: ModelTool, shaders: AppShaders) -> None:
        self.context = context
        self.tool = tool
        self.textures = AppTextures(tool)
        self.models = AppModels(tool, shaders)

    @staticmethod
    def source_stamp(layout: PackageLayout) -> str:
        """The stamp of `haylen.json` and of every file that a profile may name, which changes when one of them is saved."""
        named = {path: source for path, source in layout.unprepared().items() if AppTextures.takes(path) or AppModels.takes(path)}
        return FileStamps.digest({PackageLayout.MANIFEST: layout.folder / PackageLayout.MANIFEST, **named})

    @staticmethod
    def file_digest(path: Path) -> str | None:
        if not path.is_file():
            return None
        with path.open("rb") as file:
            return hashlib.file_digest(file, "sha256").hexdigest()

    def update(self, layout: PackageLayout) -> list[str]:
        """Prepares the assets of the package whose results are out of date, removes the results of assets that are gone or that no profile names any more, and returns the package paths of the assets that ran."""
        app = AppManifest.load(layout.folder, layout.profile)
        tasks = [*self.textures.tasks(app, layout), *self.models.tasks(app, layout)]
        PreparedAssets.check_outputs(tasks, layout)
        records = {file: PreparedRecord.read(file) for file in sorted(layout.prepared.parent.glob("*.json"))}
        own = PreparedRecord.file(layout.prepared)
        record = records.setdefault(own, {})
        tool = PreparedAssets.file_digest(self.tool.executable) if tasks else None
        ran = []
        for task in tasks:
            saved = PreparedAssets.stamp(task)
            files = [PreparedAssets.file_digest(file) for file in (task.source, *task.parts)]
            inputs = hashlib.sha256(json.dumps([tool, files, task.output, task.options], sort_keys=True).encode()).hexdigest()
            if PreparedAssets.holds(record.get(task.path), inputs, layout.prepared):
                continue
            made = PreparedAssets.made_elsewhere(records, task, inputs)
            if made is not None:
                outputs = PreparedAssets.write(task, layout.prepared, functools.partial(PreparedAssets.copy, *made))
            else:
                outputs = PreparedAssets.write(task, layout.prepared, functools.partial(PreparedAssets.run, task))
                if outputs:
                    self.context.terminal.success(f"Prepared `{Repository.shown(task.source)}`.")
                    ran.append(task.path)
                # A source that was saved while the tool read it may not be the one that the result holds, so the asset runs again.
                if PreparedAssets.stamp(task) != saved:
                    inputs = PreparedAssets.UNKNOWN
            # The record is written after every asset, so a preparation that stops goes on where it stopped.
            record[task.path] = {"inputs": inputs, "outputs": {output: PreparedAssets.file_digest(layout.prepared / output) for output in outputs}, "replaces": list(task.replaces)}
            PreparedRecord.write(own, record)

        # What an asset replaces also follows the other files of the package, such as a second model that starts to read the same buffer.
        kept = {task.path: {**record[task.path], "replaces": list(task.replaces)} for task in tasks}
        Folders.keep_only(layout.prepared, {output for entry in kept.values() for output in entry["outputs"]})
        if kept != PreparedRecord.read(own):
            PreparedRecord.write(own, kept)
        return ran

    @staticmethod
    def stamp(task: AssetTask) -> str:
        """The stamp of the files of an asset, which moves with every save, also with one that brings back what a file held before."""
        return FileStamps.digest({str(file): file for file in (task.source, *task.parts)})

    @staticmethod
    def write(task: AssetTask, folder: Path, work: Callable[[Path], None]) -> list[str]:
        """Lets the work write the files of an asset aside, puts them into the folder of the platform, the file that names the others last, and returns their package paths."""
        with StagedFiles.folder(folder) as staged:
            (staged / task.output).parent.mkdir(parents=True, exist_ok=True)
            work(staged)
            outputs = [output for output in task.outputs if (staged / output).is_file()]
            for output in reversed(outputs):
                StagedFiles.place(staged / output, folder / output)
        return outputs

    @staticmethod
    def run(task: AssetTask, staged: Path) -> None:
        task.work(staged / task.output)

    @staticmethod
    def copy(source: Path, outputs: list[str], staged: Path) -> None:
        for output in outputs:
            shutil.copy2(source / output, staged / output)

    @staticmethod
    def check_outputs(tasks: list[AssetTask], layout: PackageLayout) -> None:
        """Stops for an asset whose result would take the package path of another file of the package, such as `sky.exr` beside a `sky.ktx2`."""
        files = layout.unprepared()
        for task in tasks:
            for output in task.outputs:
                if output != task.path and output not in task.replaces and output in files:
                    raise BuildError(
                        f"The asset `{Repository.shown(task.source)}` becomes the file `{output}` of the package, which `{Repository.shown(files[output])}` takes too. Rename one of them, or delete the one that the app does not need."
                    )

    @staticmethod
    def holds(entry: Mapping[str, object] | None, inputs: str, folder: Path) -> bool:
        """Whether an entry of a record describes the result of the inputs, which its folder still holds as the preparation wrote it."""
        return entry is not None and entry["inputs"] == inputs and all(PreparedAssets.file_digest(folder / output) == digest for output, digest in entry["outputs"].items())

    @staticmethod
    def made_elsewhere(records: Mapping[Path, Mapping[str, Mapping[str, object]]], task: AssetTask, inputs: str) -> tuple[Path, list[str]] | None:
        """The folder of another platform that holds the same result, with the package paths of its files, or none when no platform holds it."""
        for file, record in records.items():
            entry = record.get(task.path)
            if PreparedAssets.holds(entry, inputs, file.with_suffix("")):
                return file.with_suffix(""), list(entry["outputs"])
        return None
