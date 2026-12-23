import sys
from pathlib import Path

import bpy


class ModelWriter:
    """The script that Blender runs to write the models that the tests of the conversion read, `<folder>` after `--`: a crate two meters wide at `(1, 2, 3)` of Blender with a painted material that slides along `x` for a second, in every format that Blender writes, and a Blender file that also holds a skinned mesh with a modifier, a face with a shape key and an object that a constraint moves."""

    @staticmethod
    def main() -> None:
        folder = Path(sys.argv[sys.argv.index("--") + 1])
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.context.scene.frame_end = 25
        crate = ModelWriter.crate(folder)
        bpy.ops.wm.stl_export(filepath=str(folder / "crate.stl"))
        bpy.ops.wm.ply_export(filepath=str(folder / "crate.ply"))
        bpy.ops.wm.obj_export(filepath=str(folder / "crate box.obj"), forward_axis="NEGATIVE_Z", up_axis="Y", path_mode="RELATIVE")

        crate.keyframe_insert("location", frame=1)
        crate.location.x = 5
        crate.keyframe_insert("location", frame=25)
        bpy.ops.export_scene.fbx(filepath=str(folder / "crate.fbx"), path_mode="RELATIVE")
        bpy.ops.wm.usd_export(filepath=str(folder / "crate.usda"), export_animation=True)
        bpy.ops.wm.usd_export(filepath=str(folder / "crate.usdz"), export_animation=True)
        bpy.ops.wm.alembic_export(filepath=str(folder / "crate.abc"), as_background_job=False)

        ModelWriter.follower(crate)
        ModelWriter.skin()
        ModelWriter.face()
        bpy.ops.wm.save_as_mainfile(filepath=str(folder / "crate.blend"), relative_remap=True)

    @staticmethod
    def crate(folder: Path) -> bpy.types.Object:
        image = bpy.data.images.new("paint", 4, 4)
        image.pixels = [0.5] * 64
        image.filepath_raw = str(folder / "paint.png")
        image.file_format = "PNG"
        image.save()

        material = bpy.data.materials.new("Paint")
        material.use_nodes = True
        surface = material.node_tree.nodes["Principled BSDF"]
        surface.inputs["Roughness"].default_value = 0.25
        texture = material.node_tree.nodes.new("ShaderNodeTexImage")
        texture.image = image
        material.node_tree.links.new(texture.outputs["Color"], surface.inputs["Base Color"])
        bpy.ops.mesh.primitive_cube_add(size=2, location=(1, 2, 3))
        crate = bpy.context.object
        crate.name = "Crate"
        crate.data.materials.append(material)
        return crate

    @staticmethod
    def follower(target: bpy.types.Object) -> None:
        follower = bpy.data.objects.new("Follower", None)
        bpy.context.scene.collection.objects.link(follower)
        follower.constraints.new("COPY_LOCATION").target = target

    @staticmethod
    def skin() -> None:
        bpy.ops.object.armature_add()
        armature = bpy.context.object
        bpy.ops.mesh.primitive_cube_add(size=1)
        skin = bpy.context.object
        skin.name = "Skin"
        skin.parent = armature
        skin.vertex_groups.new(name="Bone").add(range(8), 1.0, "REPLACE")
        skin.modifiers.new("Armature", "ARMATURE").object = armature
        skin.modifiers.new("Copies", "ARRAY").count = 3

    @staticmethod
    def face() -> None:
        bpy.ops.mesh.primitive_cube_add(size=1)
        face = bpy.context.object
        face.name = "Face"
        face.shape_key_add(name="Basis")
        face.shape_key_add(name="Smile").data[0].co.x += 1
        face.modifiers.new("Bevel", "BEVEL")


if __name__ == "__main__":
    ModelWriter.main()
