import sys
from pathlib import Path
from typing import ClassVar

import bpy


class ModelConversion:
    """The script that Blender runs without a window, with `--background --factory-startup --python`, to convert one model: `import <source> <output> <scale>` reads a model of a format that Blender imports and writes it as a GLB file in meters with `+Y` up, scaled by `scale` for the formats without a unit, and `export <source> <output>` reads a GLB file and writes it in the format of the suffix of the output. It prints one line that starts with `Error: ` and exits with 1 when the model does not convert."""

    class ConversionError(Exception):
        """A model that the script cannot convert, whose message the tooling shows."""

    # The oldest Blender whose importers and exporters the script calls, which the tooling checks before it runs the script.
    MINIMUM = (4, 2)
    IMPORTERS: ClassVar[dict[str, str]] = {
        ".fbx": "fbx",
        ".obj": "obj",
        ".stl": "stl",
        ".ply": "ply",
        ".usd": "usd",
        ".usda": "usd",
        ".usdc": "usd",
        ".usdz": "usd",
        ".abc": "alembic",
        ".blend": "blend",
        ".bvh": "bvh",
        ".gltf": "gltf",
        ".glb": "gltf",
    }
    EXPORTERS: ClassVar[dict[str, str]] = {".usdz": "usd", ".usd": "usd", ".usda": "usd", ".usdc": "usd", ".obj": "obj", ".stl": "stl", ".ply": "ply", ".fbx": "fbx"}

    @staticmethod
    def main() -> None:
        arguments = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
        try:
            if bpy.app.version[:2] < ModelConversion.MINIMUM:
                raise ModelConversion.ConversionError(
                    f"This Blender is version {bpy.app.version_string}, and the conversion needs Blender {'.'.join(str(part) for part in ModelConversion.MINIMUM)} or later."
                )
            if len(arguments) == 4 and arguments[0] == "import":
                ModelConversion.convert_in(Path(arguments[1]), Path(arguments[2]), float(arguments[3]))
            elif len(arguments) == 3 and arguments[0] == "export":
                ModelConversion.convert_out(Path(arguments[1]), Path(arguments[2]))
            else:
                raise ModelConversion.ConversionError("The script takes import <source> <output> <scale> or export <source> <output>.")
        except (ModelConversion.ConversionError, ValueError, RuntimeError, OSError) as error:
            print(f"Error: {error}", flush=True)
            sys.exit(1)

    @staticmethod
    def convert_in(source: Path, output: Path, scale: float) -> None:
        """Imports the model into an empty scene, scales what it brought and writes the scene as one GLB file."""
        kind = ModelConversion.IMPORTERS.get(source.suffix.lower())
        if kind is None:
            raise ModelConversion.ConversionError(f'Blender does not import the model "{source.name}", whose format "{source.suffix}" it does not read.')
        if kind == "blend":
            bpy.ops.wm.open_mainfile(filepath=str(source))
        else:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            ModelConversion.read(kind, source)
        if scale != 1.0:
            ModelConversion.scale(scale)
        output.parent.mkdir(parents=True, exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=str(output), export_format="GLB", export_yup=True, export_apply=True, export_animations=True, export_extras=True)

    @staticmethod
    def read(kind: str, source: Path) -> None:
        """Calls the importer of the kind, with the axes of glTF where the importer takes them."""
        path = str(source)
        if kind == "fbx":
            bpy.ops.import_scene.fbx(filepath=path)
        elif kind == "obj":
            bpy.ops.wm.obj_import(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y")
        elif kind == "stl":
            bpy.ops.wm.stl_import(filepath=path)
        elif kind == "ply":
            bpy.ops.wm.ply_import(filepath=path)
        elif kind == "usd":
            bpy.ops.wm.usd_import(filepath=path)
        elif kind == "alembic":
            bpy.ops.wm.alembic_import(filepath=path)
        elif kind == "bvh":
            bpy.ops.import_anim.bvh(filepath=path)
        else:
            bpy.ops.import_scene.gltf(filepath=path)

    @staticmethod
    def scale(factor: float) -> None:
        """Scales every root object of the scene around the origin, so the transforms of the roots in the GLB file turn the units of the model into meters."""
        roots = [item for item in bpy.context.scene.objects if item.parent is None]
        for item in roots:
            item.scale = tuple(component * factor for component in item.scale)
            item.location = tuple(component * factor for component in item.location)

    @staticmethod
    def convert_out(source: Path, output: Path) -> None:
        """Imports a GLB file into an empty scene and writes it in the format of the suffix of the output."""
        kind = ModelConversion.EXPORTERS.get(output.suffix.lower())
        if kind is None:
            raise ModelConversion.ConversionError(f'Blender does not export the format "{output.suffix}".')
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(source))
        output.parent.mkdir(parents=True, exist_ok=True)
        path = str(output)
        if kind == "usd":
            bpy.ops.wm.usd_export(filepath=path)
        elif kind == "obj":
            bpy.ops.wm.obj_export(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y")
        elif kind == "stl":
            bpy.ops.wm.stl_export(filepath=path)
        elif kind == "ply":
            bpy.ops.wm.ply_export(filepath=path)
        else:
            bpy.ops.export_scene.fbx(filepath=path)


if __name__ == "__main__":
    ModelConversion.main()
