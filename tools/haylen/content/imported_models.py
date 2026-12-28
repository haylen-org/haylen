import hashlib
import json
from collections.abc import Collection, Mapping
from pathlib import Path

from haylen.content.gltf_references import GltfReferences
from haylen.content.model_conversion import ModelConversion
from haylen.content.model_metadata import ModelMetadata
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.file_stamps import FileStamps
from haylen.core.file_suffix import FileSuffix
from haylen.core.repository import Repository
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.model_formats import ModelFormats
from haylen.model.package_layout import PackageLayout
from haylen.model.prepared_record import PreparedRecord
from haylen.toolchains.blender import Blender


class ImportedModels:
    """Converts the models of the content of an app and of its plugins whose formats the engine does not read into GLB files in the import cache of the app, through Blender, so the package carries `models/ship.glb` for a `models/ship.fbx` and the app loads it by that path. A glTF file that requires the archived extension that only Blender reads converts too. The profile of `models` of a model gives its scale, and with `convert` off keeps the model as it is, as a plugin that loads its format at run time does. A model converts again only when it, a file that it reads, its scale, the script or Blender changed, and every product of the app shares its GLB file."""

    # The materials of OBJ files, which only their conversion reads.
    MATERIALS = ".mtl"
    # The seconds that a file system has to give a file a later time, whose step is milliseconds on Linux and two seconds at most on the disks of cameras.
    STEP_SECONDS = 10

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.conversion = ModelConversion(context)

    @staticmethod
    def source_stamp(layout: PackageLayout) -> str:
        """The stamp of `haylen.json`, of every model that may convert and of the files that the converted ones read, which changes when one of them is saved."""
        models = {path: source for path, source in layout.sources().items() if layout.converts(path)}
        reads = {name: Path(name) for entry in layout.conversions().values() for name in entry["reads"]}
        return FileStamps.digest({PackageLayout.MANIFEST: layout.folder / PackageLayout.MANIFEST, **models, **reads})

    def update(self, layout: PackageLayout) -> list[str]:
        """Converts the models of the package whose GLB files are out of date, removes the GLB files of models that are gone, and returns the package paths of the models that ran."""
        models = ImportedModels.models(layout)
        ImportedModels.check_outputs(models, layout)
        record_file = PreparedRecord.file(layout.imported)
        saved = PreparedRecord.read(record_file)
        record = ImportedModels.without_gone(saved, models, layout)
        tool = self.tool(models)
        ran = []
        for path, source in models.items():
            scale = ImportedModels.scale(layout, path)
            inputs = hashlib.sha256(json.dumps([tool, PreparedAssets.file_digest(source), path, scale]).encode()).hexdigest()
            entry = record.get(path)
            if PreparedAssets.holds(entry, inputs, layout.imported) and all(PreparedAssets.file_digest(Path(name)) == digest for name, digest in entry["reads"].items()):
                continue
            record[path] = self.convert(layout, path, source, scale, inputs)
            # The record is written after every model, so a build that stops goes on where it stopped.
            PreparedRecord.write(record_file, record)
            ran.append(path)

        for path, replaces in ImportedModels.replaced(models, record, layout).items():
            record[path] = {**record[path], "replaces": replaces}
        if record != PreparedRecord.read(record_file):
            PreparedRecord.write(record_file, record)
        kept = {output for entry in record.values() for output in entry["outputs"]}
        for output in {output for entry in saved.values() for output in entry["outputs"]} - kept:
            (layout.imported / output).unlink(missing_ok=True)
        return ran

    @staticmethod
    def models(layout: PackageLayout) -> dict[str, Path]:
        """The files of the package that Blender converts, by their package paths."""
        found = {path: source for path, source in layout.sources().items() if layout.converts(path)}
        return {path: source for path, source in found.items() if ModelFormats.is_imported(path) or ModelConversion.requires_archived(GltfReferences.read(source))}

    @staticmethod
    def scale(layout: PackageLayout, path: str) -> float:
        """The meters of one unit of a model, which its profile gives."""
        profile = AssetProfiles.of_asset(layout.models, PackageLayout.asset_path(path))
        return float(profile.get("scale", 1.0)) if profile is not None else 1.0

    def tool(self, models: Mapping[str, Path]) -> list[str]:
        """What converts the models, the script and the Blender of this machine, or fails with the first model that needs Blender on a machine without it."""
        if not models:
            return []
        program = Blender.find(self.context.environment)
        if program is None:
            shown = Repository.shown(next(iter(models.values())))
            raise MissingToolchainError(
                f"The model `{shown}` needs Blender, which converts models of other formats than glTF, and this machine has none. {Blender.INSTALL} Or export the model as glTF."
            )
        return [str(PreparedAssets.file_digest(ModelConversion.SCRIPT)), FileStamps.digest({"blender": program})]

    def convert(self, layout: PackageLayout, path: str, source: Path, scale: float, inputs: str) -> dict[str, object]:
        """Converts one model and returns its entry of the record."""
        output = ModelFormats.output(path)
        with StagedFiles.folder(layout.imported) as folder:
            started = self.next_time(folder)
            stamp = FileStamps.digest({path: source})
            staged = folder / Path(output).name
            named = self.conversion.convert(source, staged, scale, ModelMetadata(path=PackageLayout.asset_path(path)))
            reads = {str(file): PreparedAssets.file_digest(file) for file in named}
            StagedFiles.place(staged, layout.imported / output)
            # The folder changes as the GLB file leaves it, so its time tells when the digests above were taken.
            ended = folder.stat().st_mtime_ns
        self.context.terminal.success(f"Converted `{Repository.shown(source)}` into `{output}` of the package.")
        # A model that was saved while Blender read it, or a file that it names, may not be the one that the GLB file holds, so it converts again.
        reads |= {name: PreparedAssets.UNKNOWN for name in reads if ImportedModels.saved_between(Path(name), started, ended)}
        unchanged = FileStamps.digest({path: source}) == stamp
        return {"inputs": inputs if unchanged else PreparedAssets.UNKNOWN, "outputs": {output: PreparedAssets.file_digest(layout.imported / output)}, "replaces": [], "reads": reads}

    def next_time(self, folder: Path) -> int:
        """Waits until the file system of a folder gives a later time than that of the folder, and returns it in nanoseconds, so a file saved before has an earlier one, however long the step of that clock is."""
        made = folder.stat().st_mtime_ns
        mark = folder / "started"
        deadline = self.context.clock.monotonic() + ImportedModels.STEP_SECONDS
        while self.context.clock.monotonic() < deadline:
            mark.touch()
            time = mark.stat().st_mtime_ns
            if time > made:
                return time
            self.context.clock.sleep(0.001)
        raise BuildError(f"The disk of `{Repository.shown(folder.parent)}` gives every file the same time, so no build can tell when a model was saved. Build the app on another disk.")

    @staticmethod
    def saved_between(file: Path, started: int, ended: int) -> bool:
        """Whether a file was saved between two times of the file system, in nanoseconds."""
        return file.is_file() and started <= file.stat().st_mtime_ns <= ended

    @staticmethod
    def without_gone(record: Mapping[str, Mapping[str, object]], models: Collection[str], layout: PackageLayout) -> dict[str, Mapping[str, object]]:
        """The record without the models of this package that went away or that no longer convert, while the models of another build profile stay, whose plugins or formats this package lacks."""
        return {path: entry for path, entry in record.items() if path in models or not layout.lists(path) or (ModelFormats.is_imported(path) and layout.source(path) is not None)}

    @staticmethod
    def replaced(models: Mapping[str, Path], record: Mapping[str, Mapping[str, object]], layout: PackageLayout) -> dict[str, list[str]]:
        """The package paths of the files that the package leaves out for each converted model, since only its conversion read them: the materials of an OBJ file, and a `.gltf` file with the buffers that no other glTF file of the package reads."""
        others = {path: source for path, source in layout.sources().items() if ModelFormats.is_gltf(path) and path not in models}
        shared = {buffer for path, source in others.items() for buffer in GltfReferences.paths(GltfReferences.read(source), path, "buffers")}
        found = {}
        for path, source in models.items():
            if ModelFormats.is_gltf(path):
                buffers = GltfReferences.paths(GltfReferences.read(source), path, "buffers")
                found[path] = [name for name in (path, *buffers) if name not in shared and name != ModelFormats.output(path)]
            else:
                materials = [layout.to_package(Path(name)) for name in record[path]["reads"] if FileSuffix.of(name) == ImportedModels.MATERIALS]
                found[path] = [name for name in materials if name is not None]
        return found

    @staticmethod
    def check_outputs(models: Mapping[str, Path], layout: PackageLayout) -> None:
        """Stops for two files of the app that would take one path of the package, such as `ship.fbx` beside `ship.glb` or `ship.obj`."""
        owners = {path: source for path, source in layout.sources().items() if path not in models}
        for path, source in models.items():
            output = ModelFormats.output(path)
            owner = owners.setdefault(output, source)
            if owner != source:
                raise BuildError(
                    f"The model `{Repository.shown(source)}` becomes the file `{output}` of the package, which `{Repository.shown(owner)}` takes too. Rename one of them, or move the one that the app does not need out of `content`."
                )
