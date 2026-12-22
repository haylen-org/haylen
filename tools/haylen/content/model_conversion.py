import json
import shutil
import struct
from pathlib import Path, PurePosixPath

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.blender import Blender


class ModelConversion:
    """Converts models between glTF and the formats that Blender reads and writes, with Blender run without a window and the script `blender/model_conversion.py` of the package. A GLB file and a `.gltf` file go into an app as they are, unless they require an extension that glTF archived, which Blender reads and the engine does not, and every other model goes through Blender, which writes a GLB file in meters with `+Y` up."""

    # The script that Blender runs, beside this module.
    SCRIPT = Path(__file__).parent / "blender" / "model_conversion.py"
    # The formats that Blender imports without extensions, which the conversion turns into GLB files.
    IMPORTED = (".fbx", ".obj", ".stl", ".ply", ".usd", ".usda", ".usdc", ".usdz", ".abc", ".blend", ".bvh")
    # The formats that Blender exports from a GLB file, such as USDZ for the previews of augmented reality and the formats of 3D printing.
    EXPORTED = ("usdz", "usd", "obj", "stl", "ply", "fbx")
    GLTF = (".glb", ".gltf")
    # The extensions that glTF archived, which only Blender still reads.
    ARCHIVED = ("KHR_materials_pbrSpecularGlossiness", "KHR_techniques_webgl", "KHR_materials_cmnBlinnPhong")
    # A conversion reads and writes a whole scene, which takes minutes for a large one on a busy machine.
    CONVERSION_SECONDS = 1800

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def archived_extensions(model: Path) -> list[str]:
        """The archived extensions that a glTF file uses, from the JSON of a `.gltf` file or of the first chunk of a GLB file."""
        data = model.read_bytes()
        if model.suffix.lower() == ".glb":
            if len(data) < 20 or data[:4] != b"glTF":
                raise InvalidOptionError(f"The model `{Repository.shown(model)}` is no GLB file. Name a valid glTF file.")
            (length,) = struct.unpack_from("<I", data, 12)
            data = data[20 : 20 + length]
        try:
            document = json.loads(data)
        except (json.JSONDecodeError, UnicodeDecodeError) as error:
            raise InvalidOptionError(f"The model `{Repository.shown(model)}` holds no valid JSON of glTF. Name a valid glTF file.") from error
        used = [*document.get("extensionsUsed", []), *document.get("extensionsRequired", [])]
        return [name for name in ModelConversion.ARCHIVED if name in used]

    @staticmethod
    def import_output(app: Path, source: Path, output: str | None) -> Path:
        """The GLB file of the content that an import writes: the path that `output` names in the content, or the path of the source in the content with the suffix `.glb`, or `models/<name>.glb` for a source outside the content."""
        content = app / "content"
        if output is not None:
            target = PurePosixPath(output)
            if target.is_absolute() or ".." in target.parts or target.parts[:1] == ("content",) or target.suffix != ".glb":
                raise InvalidOptionError(f'The output "{output}" is no GLB file of the content of the app. Name one as the engine does, such as "models/ship.glb", without "content/".')
            return content / Path(*target.parts)
        if source.resolve().is_relative_to(content.resolve()):
            return source.resolve().with_suffix(".glb")
        return content / "models" / f"{source.stem}.glb"

    def run_blender(self, arguments: list[object]) -> None:
        """Runs the script in Blender without a window, or fails with the sentence that the script printed."""
        program = Blender.require(self.context.process, self.context.environment)
        command = [program, "--background", "--factory-startup", "--python-exit-code", "1", "--python", ModelConversion.SCRIPT, "--", *arguments]
        answer = self.context.process.attempt(command, seconds=ModelConversion.CONVERSION_SECONDS)
        if answer.code == 0:
            return
        said = [line.removeprefix("Error: ") for line in answer.text.splitlines() if line.startswith("Error: ")]
        raise BuildError(said[-1] if said else 'Blender did not convert the model and said nothing that explains why. Run the command again with "--verbose" to see its output.', details=answer.text)

    def import_model(self, app: Path, source: Path, output: str | None, scale: float) -> Path:
        """Writes the source into the content of the app as a GLB file and returns it: a glTF file as it is, unless it uses an archived extension, and every other format through Blender."""
        if not source.is_file():
            raise InvalidOptionError(f"The model `{Repository.shown(source)}` does not exist. Name a model file.")
        if scale <= 0:
            raise InvalidOptionError(f'The option "--scale" takes a number above zero, not {scale}.')
        suffix = source.suffix.lower()
        if suffix not in (*ModelConversion.GLTF, *ModelConversion.IMPORTED):
            raise InvalidOptionError(
                f'The model `{Repository.shown(source)}` is of the format "{suffix}", which Haylen does not import. Export it as glTF, or as one of {", ".join(f'"{name}"' for name in ModelConversion.IMPORTED)}.'
            )
        target = ModelConversion.import_output(app, source, output)
        if target.resolve() == source.resolve():
            raise InvalidOptionError(f"The model `{Repository.shown(source)}` is already a GLB file of the content of the app. Name another output.")
        target.parent.mkdir(parents=True, exist_ok=True)
        if suffix == ".glb" and scale == 1.0 and not ModelConversion.archived_extensions(source):
            shutil.copyfile(source, target)
            return target
        if suffix == ".gltf" and scale == 1.0 and not ModelConversion.archived_extensions(source):
            raise InvalidOptionError(f"The model `{Repository.shown(source)}` is a glTF file that the app loads as it is. Copy it with the files it names into the content of the app.")
        self.run_blender(["import", source.resolve(), target.resolve(), scale])
        return target

    def export_model(self, source: Path, export_format: str, output: Path) -> Path:
        """Writes a GLB or glTF file into another format through Blender and returns the file."""
        if export_format not in ModelConversion.EXPORTED:
            raise InvalidOptionError(f'The format "{export_format}" is no format that Haylen exports. Name one of {", ".join(f'"{name}"' for name in ModelConversion.EXPORTED)}.')
        if not source.is_file() or source.suffix.lower() not in ModelConversion.GLTF:
            raise InvalidOptionError(f"The model `{Repository.shown(source)}` is no glTF file. Name a GLB or glTF file.")
        if output.suffix.lower() != f".{export_format}":
            raise InvalidOptionError(f'The output `{Repository.shown(output)}` does not end with ".{export_format}". Name a file of the format.')
        self.run_blender(["export", source.resolve(), output.resolve()])
        return output
