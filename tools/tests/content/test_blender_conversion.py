import os
import struct
from collections.abc import Mapping
from pathlib import Path

import pytest

from haylen.content.model_conversion import ModelConversion
from haylen.content.model_metadata import ModelMetadata
from haylen.core.errors.build_error import BuildError
from haylen.toolchains.blender import Blender
from tests.support.fake_blender import FakeBlender
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(Blender.find(os.environ) is None, reason="This machine has no Blender, which converts the models of the test.")
class BlenderConversionTest:
    """The Blender of this machine converts a model of every format into a GLB file that keeps its place, its size, its material and its motion."""

    WRITER = Path(__file__).parents[1] / "support" / "blender" / "model-writer.py"
    # The variables that name the display of a Linux machine, which the conversion never needs.
    DISPLAYS = frozenset({"DISPLAY", "WAYLAND_DISPLAY"})
    MOTION = """HIERARCHY
ROOT Hips
{
OFFSET 0 0 0
CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation
JOINT Leg
{
OFFSET 0 100 0
CHANNELS 3 Zrotation Xrotation Yrotation
End Site
{
OFFSET 0 50 0
}
}
}
MOTION
Frames: 2
Frame Time: 0.5
0 90 0 0 0 0 0 0 0
100 90 0 0 0 0 45 0 0
"""

    SCAN = """ply
format ascii 1.0
element vertex 3
property float x
property float y
property float z
property uchar red
property uchar green
property uchar blue
end_header
0 0 0 255 0 0
200 0 0 0 255 0
0 100 300 0 0 255
"""

    @pytest.fixture(scope="class")
    @classmethod
    def tooling(cls, tmp_path_factory: pytest.TempPathFactory) -> ToolingFixture:
        fixture = ToolingFixture(tmp_path_factory.mktemp("blender").resolve())
        environment = {name: value for name, value in os.environ.items() if name not in BlenderConversionTest.DISPLAYS}
        fixture.context.environment.update(environment)
        program = Blender.require(fixture.context.process, environment)
        command = [program, "--background", "--factory-startup", "--python-exit-code", "1", "--python", BlenderConversionTest.WRITER, "--", fixture.folder]
        answer = fixture.context.process.attempt(command, env=environment, seconds=ModelConversion.CONVERSION_SECONDS)
        assert answer.code == 0, answer.text
        (fixture.folder / "walk.bvh").write_text(BlenderConversionTest.MOTION, encoding="utf-8")
        (fixture.folder / "scan.ply").write_text(BlenderConversionTest.SCAN, encoding="utf-8")
        return fixture

    @staticmethod
    def convert(tooling: ToolingFixture, name: str, scale: float = 1.0) -> tuple[dict[str, object], list[str]]:
        """Converts a model and returns the document of its GLB file with the names of the files that it reads."""
        output = tooling.folder / "converted" / f"{name}.glb"
        named = ModelConversion(tooling.context).convert(tooling.folder / name, output, scale, ModelMetadata(path=name))
        return FakeBlender.document(output), [path.relative_to(tooling.folder).as_posix() for path in named]

    @staticmethod
    def node(document: Mapping[str, object], name: str) -> dict[str, object]:
        return next(node for node in document["nodes"] if node.get("name") == name)

    @staticmethod
    def corners(document: Mapping[str, object]) -> list[tuple[float, ...]]:
        """The least and the greatest corner of the first mesh in the space of its scene, whose node only moves, turns by quarters about `x` and scales alike along every axis."""
        node = next(node for node in document["nodes"] if "mesh" in node)
        position = document["accessors"][document["meshes"][node["mesh"]]["primitives"][0]["attributes"]["POSITION"]]
        x, _, _, w = node.get("rotation", [0, 0, 0, 1])
        points = [tuple(value * scale for value, scale in zip(corner, node.get("scale", [1, 1, 1]), strict=True)) for corner in (position["min"], position["max"])]
        turned = [(px, py * (w * w - x * x) - pz * 2 * x * w, pz * (w * w - x * x) + py * 2 * x * w) for px, py, pz in points]
        moved = [tuple(value + offset for value, offset in zip(point, node.get("translation", [0, 0, 0]), strict=True)) for point in turned]
        return [tuple(round(pick(axis), 4) for axis in zip(*moved, strict=True)) for pick in (min, max)]

    @staticmethod
    def moves(document: Mapping[str, object], name: str) -> bool:
        """Whether an animation moves the node of a name."""
        index = document["nodes"].index(BlenderConversionTest.node(document, name))
        return any(channel["target"] == {"node": index, "path": "translation"} for animation in document.get("animations", []) for channel in animation["channels"])

    @staticmethod
    def times(document: Mapping[str, object]) -> tuple[float, float]:
        """The first and the last time that the animations of a document key, in seconds."""
        inputs = [document["accessors"][sampler["input"]] for animation in document["animations"] for sampler in animation["samplers"]]
        return min(accessor["min"][0] for accessor in inputs), max(accessor["max"][0] for accessor in inputs)

    @pytest.mark.parametrize("name", ["crate.stl", "crate.ply", "crate box.obj"])
    def test_a_model_of_a_format_without_a_unit_takes_the_scale(self, tooling: ToolingFixture, name: str):
        document, reads = BlenderConversionTest.convert(tooling, name, 0.01)

        # STL and PLY files have their z axis up, which becomes the y axis of glTF, as the axes of the scene of Blender do.
        assert BlenderConversionTest.corners(document) == [(0.0, 0.02, -0.03), (0.02, 0.04, -0.01)]
        if name.endswith(".obj"):
            assert reads == ["crate box.mtl", "paint.png"]
            assert document["materials"][0]["pbrMetallicRoughness"]["roughnessFactor"] == pytest.approx(0.25, abs=0.01)
            assert "baseColorTexture" in document["materials"][0]["pbrMetallicRoughness"]

    def test_a_cloud_of_points_keeps_its_points_and_their_colors(self, tooling: ToolingFixture):
        document, _ = BlenderConversionTest.convert(tooling, "scan.ply", 0.01)
        primitive = document["meshes"][0]["primitives"][0]
        assert primitive["mode"] == 0
        assert document["accessors"][primitive["attributes"]["POSITION"]]["count"] == 3
        assert "COLOR_0" in primitive["attributes"]
        assert BlenderConversionTest.corners(document) == [(0.0, 0.0, -1.0), (2.0, 3.0, 0.0)]

    @pytest.mark.parametrize(("name", "reads"), [("crate.fbx", ["paint.png"]), ("crate.usda", ["textures/paint.png"]), ("crate.usdz", []), ("crate.abc", [])])
    def test_a_model_of_a_scene_keeps_its_place_its_material_and_its_motion(self, tooling: ToolingFixture, name: str, reads: list[str]):
        document, read = BlenderConversionTest.convert(tooling, name)

        assert read == reads
        assert BlenderConversionTest.corners(document) == [(0.0, 2.0, -3.0), (2.0, 4.0, -1.0)]
        moving = next(node["name"] for node in document["nodes"] if "mesh" in node)
        assert BlenderConversionTest.moves(document, moving)
        if name == "crate.fbx":
            assert BlenderConversionTest.times(document) == pytest.approx((0, 1))
        # Alembic holds no materials.
        if not name.endswith(".abc"):
            assert document["materials"][0]["pbrMetallicRoughness"]["roughnessFactor"] == pytest.approx(0.25, abs=0.01)
            assert len(document["images"]) == 1

    def test_a_blender_file_brings_its_modifiers_shape_keys_skins_and_constraints(self, tooling: ToolingFixture):
        document, reads = BlenderConversionTest.convert(tooling, "crate.blend", 2.0)

        assert reads == ["paint.png"]
        assert BlenderConversionTest.node(document, "Scale")["scale"] == [2, 2, 2]
        assert BlenderConversionTest.moves(document, "Crate")
        assert BlenderConversionTest.moves(document, "Follower")
        skin = BlenderConversionTest.node(document, "Skin")
        primitive = document["meshes"][skin["mesh"]]["primitives"][0]
        assert "skin" in skin
        assert {"JOINTS_0", "WEIGHTS_0"} <= primitive["attributes"].keys()
        # The array ends at 2.5, and the vertices of a skin are in the space of the scene, which the scale doubles.
        assert document["accessors"][primitive["attributes"]["POSITION"]]["max"][0] == pytest.approx(5)
        face = document["meshes"][BlenderConversionTest.node(document, "Face")["mesh"]]
        assert len(face["primitives"][0]["targets"]) == 1
        assert 'The mesh "Face" keeps its shape keys, so it is written without its modifiers "Bevel".' in tooling.output.getvalue()

    def test_an_export_keeps_the_place_the_material_and_the_motion_that_its_format_holds(self, tooling: ToolingFixture):
        BlenderConversionTest.convert(tooling, "crate.blend")
        source = tooling.folder / "converted" / "crate.blend.glb"
        folder = tooling.folder / "exports"
        for export_format, moves in (("usdz", True), ("fbx", True), ("obj", False)):
            file = ModelConversion(tooling.context).export_model(source, export_format, folder / f"crate.{export_format}", 1.0)
            document, _ = BlenderConversionTest.convert(tooling, file.relative_to(tooling.folder).as_posix())
            assert len(document["images"]) == 1, export_format
            assert bool(document.get("animations")) == moves, export_format
            assert len(document.get("skins", [])) >= int(moves), export_format
            # The importer draws bones with a shape of its own, which belongs to no model.
            assert all("Icosphere" not in node.get("name", "") for node in document["nodes"]), export_format
        assert (folder / "textures" / "paint.png").read_bytes() == (tooling.folder / "paint.png").read_bytes()

    @pytest.mark.parametrize("export_format", ["stl", "ply"])
    def test_an_export_for_3d_printing_takes_millimeters_and_keeps_every_triangle(self, tooling: ToolingFixture, export_format: str):
        BlenderConversionTest.convert(tooling, "crate.stl")
        name = f"print.{export_format}"
        ModelConversion(tooling.context).export_model(tooling.folder / "converted" / "crate.stl.glb", export_format, tooling.folder / name, 1000.0)

        document, _ = BlenderConversionTest.convert(tooling, name)
        assert BlenderConversionTest.corners(document) == [(0.0, 2000.0, -3000.0), (2000.0, 4000.0, -1000.0)]
        assert document["accessors"][document["meshes"][0]["primitives"][0]["indices"]]["count"] == 36

    def test_a_bvh_file_brings_its_skeleton_and_its_motion(self, tooling: ToolingFixture):
        document, _ = BlenderConversionTest.convert(tooling, "walk.bvh", 0.01)

        assert BlenderConversionTest.node(document, "Leg")["translation"] == pytest.approx([0, 1, 0])
        assert BlenderConversionTest.moves(document, "Hips")
        # The motion lasts as long as its frames say, and its skeleton is a skin, so a profile finds the joint that carries it.
        assert BlenderConversionTest.times(document) == pytest.approx((0, 0.5))
        assert [document["nodes"][joint]["name"] for joint in document["skins"][0]["joints"]] == ["Hips", "Leg"]

    def test_a_gltf_file_of_specular_and_glossiness_becomes_one_of_metal_and_roughness(self, tooling: ToolingFixture):
        archived = "KHR_materials_pbrSpecularGlossiness"
        points = struct.pack("<9f", 0, 0, 0, 1, 0, 0, 0, 1, 0)
        old = {
            "asset": {"version": "2.0", "copyright": "CC0"},
            "extensionsUsed": [archived],
            "extensionsRequired": [archived],
            "scenes": [{"nodes": [0]}],
            "nodes": [{"name": "Shard", "mesh": 0}],
            "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "material": 0}]}],
            "materials": [{"extensions": {archived: {"diffuseFactor": [1, 0, 0, 1], "glossinessFactor": 0.75}}}],
            "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 0]}],
            "bufferViews": [{"buffer": 0, "byteLength": len(points)}],
            "buffers": [{"byteLength": len(points)}],
        }
        FakeBlender.glb(tooling.folder / "old.glb", old, struct.pack("<I4s", len(points), b"BIN\0") + points)

        document, _ = BlenderConversionTest.convert(tooling, "old.glb")

        assert archived not in document["extensionsUsed"]
        assert document["materials"][0]["pbrMetallicRoughness"]["roughnessFactor"] == pytest.approx(0.25)
        assert document["extensions"]["KHR_xmp_json_ld"]["packets"][0]["dc:rights"]["rdf:_1"]["@value"] == "CC0"

    def test_a_damaged_file_and_a_missing_texture_say_what_is_wrong(self, tooling: ToolingFixture):
        (tooling.folder / "damaged.fbx").write_bytes(b"junk")
        with pytest.raises(BuildError, match=r"damaged\.fbx` was not converted\. Blender says: "):
            BlenderConversionTest.convert(tooling, "damaged.fbx")

        (tooling.folder / "bare.obj").write_text("mtllib gone.mtl\no Shard\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", encoding="utf-8")
        _, reads = BlenderConversionTest.convert(tooling, "bare.obj")
        assert reads == ["gone.mtl"]
        assert "gone.mtl, which does not exist, so its GLB file lacks it." in tooling.output.getvalue()
