import math
import re
import sys
from pathlib import Path
from typing import ClassVar

import bpy


class ModelConversion:
    """The script that Blender runs without a window, with `--background --factory-startup --python`, to convert one model: `import <source> <output> <scale>` reads a model of a format that Blender imports and writes it as a GLB file in meters with `+Y` up, scaled by `scale`, and `export <source> <output> <scale>` reads a GLB file and writes it in the format of the suffix of the output, with its first animation and its textures where the format holds them, scaled by `scale`. An import prints a line that starts with `Read: ` for each file that the model reads beside itself, one with `Missing: ` for each file that it names and that does not exist, and one with `Note: ` for what the GLB file leaves out. The script prints one line that starts with `Error: ` and exits with 1 when the model does not convert."""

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
    # The suffixes of the files of the formats of images that a GLB file holds, besides PNG.
    IMAGES: ClassVar[dict[str, str]] = {"JPEG": ".jpg", "WEBP": ".webp"}
    BONE_SHAPES = "glTF_not_exported"
    # The files of materials that a line of an OBJ file names, whose names may hold spaces.
    OBJ_MATERIALS = re.compile(r"^\s*mtllib\s+(.+?)\s*$", re.MULTILINE)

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
            elif len(arguments) == 4 and arguments[0] == "export":
                ModelConversion.convert_out(Path(arguments[1]), Path(arguments[2]), float(arguments[3]))
            else:
                raise ModelConversion.ConversionError("The script takes import <source> <output> <scale> or export <source> <output> <scale>.")
        except (ModelConversion.ConversionError, ValueError, RuntimeError, OSError) as error:
            # Blender starts the messages of its operators with the word too and splits them into lines.
            said = " ".join(str(error).split()).removeprefix("Error: ")
            ModelConversion.say("Error", said)
            sys.exit(1)

    @staticmethod
    def say(kind: str, text: object) -> None:
        print(f"{kind}: {text}", flush=True)

    @staticmethod
    def convert_in(source: Path, output: Path, scale: float) -> None:
        """Imports the model into an empty scene and writes what it brought as one GLB file."""
        kind = ModelConversion.IMPORTERS.get(source.suffix.lower())
        if kind is None:
            raise ModelConversion.ConversionError(f'Blender does not import the model "{source.name}", whose format "{source.suffix}" it does not read.')
        if kind != "blend":
            bpy.ops.wm.read_factory_settings(use_empty=True)
        ModelConversion.read(kind, source, scale)
        if not any(scene.objects for scene in bpy.data.scenes):
            raise ModelConversion.ConversionError("Blender found no object in the file, which may be damaged or empty.")

        ModelConversion.report_files(kind, source)
        for scene in bpy.data.scenes:
            ModelConversion.bake_constraints(scene)
        for item in bpy.data.objects:
            if item.type == "MESH":
                ModelConversion.apply_modifiers(item)
        if kind in ("blend", "gltf") and scale != 1.0:
            ModelConversion.scale(scale)
        output.parent.mkdir(parents=True, exist_ok=True)
        # The importer of BVH files keeps their first frame on the first frame of the scene, which is the start of the motion.
        options = {"use_mesh_vertices": True, "export_vertex_color": "ACTIVE"} if ModelConversion.holds_cloud() else {}
        bpy.ops.export_scene.gltf(filepath=str(output), export_format="GLB", export_yup=True, export_animations=True, export_extras=True, export_anim_slide_to_zero=kind == "bvh", **options)

    @staticmethod
    def holds_cloud() -> bool:
        """Whether a mesh of the scenes is a cloud of points, such as the scan of a PLY file, whose points and colors without a material the exporter of glTF writes only when it is asked to."""
        return any(item.type == "MESH" and item.data.vertices and not item.data.edges for scene in bpy.data.scenes for item in scene.objects)

    @staticmethod
    def read(kind: str, source: Path, scale: float) -> None:
        """Calls the importer of the kind, with the axes of glTF and the times of the file where the importer takes them. The importers of the other formats than Blender files and glTF apply the scale."""
        path = str(source)
        if kind == "fbx":
            bpy.ops.import_scene.fbx(filepath=path, global_scale=scale, anim_offset=0.0)
        elif kind == "obj":
            bpy.ops.wm.obj_import(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y", global_scale=scale)
        elif kind == "stl":
            bpy.ops.wm.stl_import(filepath=path, global_scale=scale)
        elif kind == "ply":
            bpy.ops.wm.ply_import(filepath=path, global_scale=scale)
        elif kind == "usd":
            bpy.ops.wm.usd_import(filepath=path, scale=scale)
        elif kind == "alembic":
            bpy.ops.wm.alembic_import(filepath=path, scale=scale)
        elif kind == "bvh":
            bpy.ops.import_anim.bvh(filepath=path, global_scale=scale, update_scene_fps=True)
        elif kind == "blend":
            bpy.ops.wm.open_mainfile(filepath=path, load_ui=False, use_scripts=False)
        else:
            bpy.ops.import_scene.gltf(filepath=path)

    @staticmethod
    def scale(factor: float) -> None:
        """Puts the objects without a parent of every scene under one that scales them around the origin, so an animation of an object plays inside the scale."""
        for scene in bpy.data.scenes:
            roots = [item for item in scene.collection.all_objects if item.parent is None]
            holder = bpy.data.objects.new("Scale", None)
            scene.collection.objects.link(holder)
            holder.scale = (factor, factor, factor)
            for item in roots:
                item.parent = holder

    @staticmethod
    def report_files(kind: str, source: Path) -> None:
        """Prints the files that the model reads beside itself, so a change of one converts the model again, and those that it names and that do not exist."""
        named = {Path(bpy.path.abspath(library.filepath)) for library in bpy.data.libraries}
        if kind == "usd":
            named |= ModelConversion.usd_files(source)
        else:
            images = [image for image in bpy.data.images if image.source in ("FILE", "SEQUENCE", "TILED") and image.packed_file is None and image.filepath]
            named |= {Path(bpy.path.abspath(image.filepath, library=image.library)) for image in images}
        if kind == "obj":
            lines = ModelConversion.OBJ_MATERIALS.findall(source.read_text(encoding="utf-8", errors="replace"))
            named |= {source.parent / name for name in lines}
        for file in sorted({file.resolve() for file in named} - {source.resolve()}):
            ModelConversion.say("Read" if file.is_file() else "Missing", file)

    @staticmethod
    def usd_files(source: Path) -> set[Path]:
        """The layers and the textures that a USD file brings from other files, apart from those inside a package of USDZ."""
        from pxr import UsdUtils

        layers, assets, unresolved = UsdUtils.ComputeAllDependencies(str(source))
        inside = f"{source}["
        found = [*(layer.realPath for layer in layers), *assets]
        missing = [name if Path(name).is_absolute() else str(source.parent / name) for name in unresolved]
        return {Path(name) for name in (*found, *missing) if name and not name.startswith(inside)}

    @staticmethod
    def bake_constraints(scene: bpy.types.Scene) -> None:
        """Writes the motion of the objects that only follow constraints, such as the caches through which Blender plays the transforms of Alembic and USD, as keys of their own, since glTF holds no constraint."""
        followers = [
            item for item in scene.collection.all_objects if any(not constraint.mute for constraint in item.constraints) and (item.animation_data is None or item.animation_data.action is None)
        ]
        if not followers:
            return
        bpy.context.window.scene = scene
        for item in bpy.context.view_layer.objects:
            item.select_set(item in followers)
        bpy.context.view_layer.objects.active = followers[0]
        bpy.ops.nla.bake(frame_start=scene.frame_start, frame_end=scene.frame_end, only_selected=True, visual_keying=True, clear_constraints=True, bake_types={"OBJECT"})

    @staticmethod
    def apply_modifiers(item: bpy.types.Object) -> None:
        """Applies the modifiers of a mesh, besides the armatures that deform it, whose skins glTF holds. A mesh with shape keys keeps them and loses its modifiers, since glTF holds no modifier and applying one drops the keys."""
        modifiers = [modifier for modifier in item.modifiers if modifier.type != "ARMATURE" and modifier.show_viewport]
        if not modifiers:
            return
        if any(modifier.type == "MESH_SEQUENCE_CACHE" for modifier in modifiers):
            ModelConversion.say("Note", f'The mesh "{item.name}" moves its vertices with a cache, which glTF does not hold, so it keeps the shape of the first frame.')
        if item.data.shape_keys is not None:
            names = ", ".join(f'"{modifier.name}"' for modifier in modifiers)
            ModelConversion.say("Note", f'The mesh "{item.name}" keeps its shape keys, so it is written without its modifiers {names}. Apply them in Blender to keep both.')
            return

        armatures = [modifier for modifier in item.modifiers if modifier.type == "ARMATURE" and modifier.show_viewport]
        for modifier in armatures:
            modifier.show_viewport = False
        graph = bpy.context.evaluated_depsgraph_get()
        mesh = bpy.data.meshes.new_from_object(item.evaluated_get(graph), preserve_all_data_layers=True, depsgraph=graph)
        mesh.name = item.data.name
        for modifier in modifiers:
            item.modifiers.remove(modifier)
        item.data = mesh
        for modifier in armatures:
            modifier.show_viewport = True

    @staticmethod
    def convert_out(source: Path, output: Path, scale: float) -> None:
        """Imports a GLB file into an empty scene and writes it in the format of the suffix of the output. The formats that name an axis take `+Y` up as glTF does, while STL and PLY take `+Z` up, as the programs of 3D printing read them."""
        kind = ModelConversion.EXPORTERS.get(output.suffix.lower())
        if kind is None:
            raise ModelConversion.ConversionError(f'Blender does not export the format "{output.suffix}".')
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(source))
        # The importer keeps the shape that it draws bones with in a collection of its own, which is no part of the model.
        shapes = bpy.data.collections.get(ModelConversion.BONE_SHAPES)
        for item in list(shapes.objects) if shapes is not None else []:
            bpy.data.objects.remove(item)
        output.parent.mkdir(parents=True, exist_ok=True)
        path = str(output)
        if kind == "usd":
            if scale != 1.0:
                ModelConversion.scale(scale)
            moves = ModelConversion.take_frames(bpy.context.scene)
            bpy.ops.wm.usd_export(filepath=path, export_animation=moves, convert_orientation=True, export_global_forward_selection="NEGATIVE_Z", export_global_up_selection="Y")
        elif kind == "obj":
            ModelConversion.write_images(output.parent / "textures")
            bpy.ops.wm.obj_export(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y", global_scale=scale, path_mode="RELATIVE")
        elif kind == "stl":
            bpy.ops.wm.stl_export(filepath=path, global_scale=scale)
        elif kind == "ply":
            bpy.ops.wm.ply_export(filepath=path, global_scale=scale)
        else:
            ModelConversion.take_frames(bpy.context.scene)
            bpy.ops.export_scene.fbx(filepath=path, global_scale=scale, path_mode="COPY", embed_textures=True)

    @staticmethod
    def take_frames(scene: bpy.types.Scene) -> bool:
        """Gives the scene the frames of the animation that the import left playing, the first one of the file, and returns whether there is one."""
        owners = [*bpy.data.objects, *bpy.data.shape_keys]
        playing = [owner.animation_data for owner in owners if owner.animation_data is not None]
        ranges = [tuple(data.action.frame_range) for data in playing if data.action is not None]
        ranges += [(strip.frame_start, strip.frame_end) for data in playing for track in data.nla_tracks if not track.mute for strip in track.strips]
        if not ranges:
            return False
        scene.frame_start = math.floor(min(start for start, _ in ranges))
        scene.frame_end = math.ceil(max(end for _, end in ranges))
        return True

    @staticmethod
    def write_images(folder: Path) -> None:
        """Writes the images that the GLB file holds as files of a folder, which the materials of an OBJ file name."""
        for image in [image for image in bpy.data.images if image.packed_file is not None]:
            folder.mkdir(parents=True, exist_ok=True)
            name = bpy.path.clean_name(Path(image.name).stem)
            file = folder / f"{name}{ModelConversion.IMAGES.get(image.file_format, '.png')}"
            file.write_bytes(image.packed_file.data)
            image.user_remap(bpy.data.images.load(str(file)))


if __name__ == "__main__":
    ModelConversion.main()
