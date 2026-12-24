import functools
import math
import shutil
from collections.abc import Mapping
from pathlib import Path, PurePosixPath

from haylen.content.gltf_references import GltfReferences
from haylen.content.model_metadata import ModelMetadata
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.file_suffix import FileSuffix
from haylen.core.repository import Repository
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.model.model_formats import ModelFormats
from haylen.toolchains.blender import Blender


class ModelConversion:
    """Converts models between glTF and the formats that Blender reads and writes, with Blender run without a window and the script `blender/model_conversion.py` of the package. A GLB file and a `.gltf` file go into an app as they are, unless they use the extension of glTF that Blender reads and the engine does not, and every other model goes through Blender, which writes a GLB file in meters with `+Y` up that keeps where the model came from in its metadata."""

    # The script that Blender runs, beside this module.
    SCRIPT = Path(__file__).parent / "blender" / "model_conversion.py"
    # The formats that Blender exports from a GLB file, such as USDZ for the previews of augmented reality and the formats of 3D printing.
    EXPORTED = ("usdz", "usd", "obj", "stl", "ply", "fbx")
    # The extension that glTF archived and that the importer of Blender still reads, whose materials it turns into those of metal and roughness.
    ARCHIVED = "KHR_materials_pbrSpecularGlossiness"
    # A conversion reads and writes a whole scene, which takes minutes for a large one on a busy machine.
    CONVERSION_SECONDS = 1800

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @functools.cached_property
    def blender(self) -> Path:
        """The program of Blender, whose version the first conversion checks for all of them."""
        return Blender.require(self.context.process, self.context.environment)

    @staticmethod
    def requires_archived(document: Mapping[str, object]) -> bool:
        """Whether a glTF file requires the archived extension, so the engine refuses it."""
        required = document.get("extensionsRequired")
        return isinstance(required, list) and ModelConversion.ARCHIVED in required

    @staticmethod
    def uses_archived(document: Mapping[str, object]) -> bool:
        """Whether a glTF file uses the archived extension, which the engine ignores where the file does not require it."""
        used = document.get("extensionsUsed")
        return ModelConversion.requires_archived(document) or (isinstance(used, list) and ModelConversion.ARCHIVED in used)

    @staticmethod
    def import_output(app: Path, source: Path, output: str | None) -> Path:
        """The GLB file of the content that an import writes: the path that `output` names in the content, or else `models/<name>.glb`."""
        content = app / "content"
        if output is None:
            return content / "models" / f"{source.stem}{ModelFormats.GLB}"
        target = PurePosixPath(output)
        if target.is_absolute() or ".." in target.parts or target.parts[:1] == ("content",) or FileSuffix.of(target) != ModelFormats.GLB:
            raise InvalidOptionError(f'The output "{output}" is no GLB file of the content of the app. Name one as the engine does, such as "models/ship.glb", without "content/".')
        return content / Path(*target.parts)

    def run_blender(self, model: Path, arguments: list[object]) -> list[str]:
        """Runs the script in Blender without a window and returns the lines that it printed, or fails with the sentence that names the model and what the script said."""
        command = [self.blender, "--background", "--factory-startup", "--disable-autoexec", "--python-exit-code", "1", "--python", ModelConversion.SCRIPT, "--", *arguments]
        answer = self.context.process.attempt(command, seconds=ModelConversion.CONVERSION_SECONDS)
        lines = answer.text.splitlines()
        if answer.code == 0:
            return lines
        said = ModelConversion.lines(lines, "Error")
        reason = f"Blender says: {said[-1]}" if said else "Blender stopped and said nothing that explains why, so the file may be damaged. Its output follows."
        raise BuildError(f"The model `{Repository.shown(model)}` was not converted. {reason}", details=answer.text)

    @staticmethod
    def check_scale(scale: float) -> None:
        if not 0 < scale < math.inf:
            raise InvalidOptionError(f'The option "--scale" takes a number above zero, not {scale}.')

    @staticmethod
    def lines(printed: list[str], kind: str) -> list[str]:
        """What the script printed after the word of a kind of line, such as `Read`."""
        return [line.removeprefix(f"{kind}: ") for line in printed if line.startswith(f"{kind}: ")]

    def convert(self, source: Path, output: Path, scale: float, metadata: ModelMetadata) -> list[Path]:
        """Converts a model into a GLB file through Blender, shows what the model names and lacks and what the GLB file leaves out, and returns the files that the model names beside itself, whose change converts it again."""
        printed = self.run_blender(source, ["import", source.resolve(), output.resolve(), scale])
        metadata.write(output, GltfReferences.read(source) if ModelFormats.is_gltf(source.name) else {})
        shown = Repository.shown(source)
        missing = [Path(name) for name in ModelConversion.lines(printed, "Missing")]
        for file in missing:
            self.context.terminal.warning(f"The model `{shown}` names `{Repository.shown(file)}`, which does not exist, so its GLB file lacks it.")
        for note in ModelConversion.lines(printed, "Note"):
            self.context.terminal.note(f"In `{shown}`: {note}")
        return [*(Path(name) for name in ModelConversion.lines(printed, "Read")), *missing]

    def import_model(self, app: Path, source: Path, output: str | None, scale: float, metadata: ModelMetadata) -> Path:
        """Writes the source into the content of the app as a GLB file and returns it: a GLB file as it is, unless it uses the archived extension, and every other format through Blender."""
        shown = Repository.shown(source)
        if not source.is_file():
            raise InvalidOptionError(f"The model `{shown}` does not exist. Name a model file.")
        ModelConversion.check_scale(scale)
        gltf = ModelFormats.is_gltf(source.name)
        if not gltf and not ModelFormats.is_imported(source.name):
            formats = ", ".join(f'"{name}"' for name in ModelFormats.IMPORTED)
            raise InvalidOptionError(f'The model `{shown}` is of the format "{FileSuffix.of(source)}", which Haylen does not import. Export it as glTF, or as one of {formats}.')
        if source.resolve().is_relative_to((app / "content").resolve()):
            raise InvalidOptionError(f"The model `{shown}` lies in the content of the app, whose models every build converts already. Move it out of `content` to keep its GLB file there instead.")

        document = GltfReferences.read(source) if gltf else {}
        if gltf and not document:
            raise InvalidOptionError(f"The model `{shown}` holds no valid glTF. Name a valid glTF file.")
        target = ModelConversion.import_output(app, source, output)
        converts = not gltf or scale != 1.0 or ModelConversion.uses_archived(document)
        if not converts and FileSuffix.of(source) != ModelFormats.GLB:
            raise InvalidOptionError(f"The model `{shown}` is a glTF file that the app loads as it is. Copy it with the files it names into the content of the app.")
        with StagedFiles.folder(target) as staged:
            if converts:
                self.convert(source, staged / target.name, scale, metadata)
            else:
                shutil.copyfile(source, staged / target.name)
                if metadata.is_given:
                    metadata.write(staged / target.name, document)
            StagedFiles.place(staged / target.name, target)
        return target

    def export_model(self, source: Path, export_format: str, output: Path, scale: float) -> Path:
        """Writes a GLB or glTF file into another format through Blender, with `scale` units of the output for each meter, and returns the file."""
        if export_format not in ModelConversion.EXPORTED:
            raise InvalidOptionError(f'The format "{export_format}" is no format that Haylen exports. Name one of {", ".join(f'"{name}"' for name in ModelConversion.EXPORTED)}.')
        if not source.is_file() or not ModelFormats.is_gltf(source.name):
            raise InvalidOptionError(f"The model `{Repository.shown(source)}` is no glTF file. Name a GLB or glTF file.")
        ModelConversion.check_scale(scale)
        if FileSuffix.of(output) != f".{export_format}":
            raise InvalidOptionError(f'The output `{Repository.shown(output)}` does not end with ".{export_format}". Name a file of the format.')
        self.run_blender(source, ["export", source.resolve(), output.resolve(), scale])
        return output
