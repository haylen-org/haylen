"""Writes the models of the tests of 3D nodes into `content/nodes-3d/` from Blender, made for the project in the chunky toy style of the samples.

The files are the hook of the tower crane, the plants of the garden, the windmill with its sails as a node of their own and the bird of the flock. Each mesh keeps one primitive for each part that takes its own material, and each material is named after its part, such as `petal` or `stem`, so the tests give the parts their materials by name. Blender runs it without a window, with the folder of the files after `--`:

`PYTHONPATH=tools /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-use-system-env --python samples/tests/tools/nodes-3d/write-models.py -- samples/tests/content/nodes-3d`

Blender models with `z` up and the exporter writes glTF with `y` up, so the front of a model, `+z` in glTF, is `-y` here, and its forward, `-z` in glTF, is `+y` here. Every run writes the same vertices and the same triangles, which the exporter may list in another order.
"""

import math

import bmesh
import bpy
from mathutils import Matrix, Vector

from haylen_art.blender_model import BlenderModel


class NodeModels:
    """Builds the meshes of the models of the tests of 3D nodes in Blender and exports each model as a GLB file."""

    @staticmethod
    def main() -> None:
        """Writes every model into the folder after `--` on the command line."""
        BlenderModel.write({"crane-hook": (NodeModels.hook,), "plants": (NodeModels.plants,), "windmill": (NodeModels.windmill,), "bird": (NodeModels.bird,)})

    @staticmethod
    def blob(radius: float, transform: Matrix, seed: int) -> bmesh.types.BMesh:
        """A round lump of leaves: a sphere of even triangles pushed in and out by waves that the seed shifts, so each lump is its own."""
        part = bmesh.new()
        bmesh.ops.create_icosphere(part, subdivisions=3, radius=radius)
        for vertex in part.verts:
            direction = vertex.co.normalized()
            wave = math.sin(direction.x * 5 + seed) * math.sin(direction.y * 4 + seed * 2) * math.sin(direction.z * 5 + seed * 3)
            vertex.co = direction * radius * (1 + 0.12 * wave)
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def leaf(length: float, width: float, transform: Matrix, segments: int = 12, rings: int = 8) -> bmesh.types.BMesh:
        """A leaf: a flat oval along `+x` that curls up toward its tip, thick enough to cast a shadow."""
        part = BlenderModel.ball(0.5, Matrix.Diagonal((length, width, width * 0.18, 1)) @ Matrix.Translation((0.5, 0, 0)), segments, rings)
        for vertex in part.verts:
            along = vertex.co.x / length
            vertex.co.z += along * along * length * 0.35
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def petal_ring(count: int, center: Vector, reach: float, length: float, width: float, tilt: float) -> bmesh.types.BMesh:
        """The petals of a flower head that faces `-y`, a ring of flat ovals around the heart tilted forward by the angle."""
        part = bmesh.new()
        facing = Matrix.Rotation(math.radians(80), 4, "X")
        for index in range(count):
            turn = Matrix.Rotation(math.tau * index / count, 4, "Z")
            petal = BlenderModel.ball(
                0.5, Matrix.Translation(center) @ facing @ turn @ Matrix.Translation((reach, 0, 0)) @ Matrix.Rotation(tilt, 4, "Y") @ Matrix.Diagonal((length, width, width * 0.2, 1)), 10, 6
            )
            scratch = bpy.data.meshes.new("petal")
            petal.to_mesh(scratch)
            part.from_mesh(scratch)
            bpy.data.meshes.remove(scratch)
            petal.free()
        return part

    @staticmethod
    def stem(height: float, lean: float, radius: float) -> tuple[list[tuple[float, float, float]], list[float]]:
        """The points of a stem that leans a little as it rises."""
        return [(lean * (step / 6) ** 2, 0, height * step / 6) for step in range(7)], [radius] * 7

    @staticmethod
    def hook() -> None:
        """The hook of the crane: a thick shank that bends into a J and tapers to a point, opening toward `+x`, under an eye for the cable, hanging from the origin."""
        bend = [(0, 0, -0.04), (0, 0, -0.12), (-0.01, 0, -0.2), (0.0, 0, -0.27), (0.05, 0, -0.33), (0.12, 0, -0.345), (0.18, 0, -0.315), (0.205, 0, -0.255), (0.2, 0, -0.2), (0.19, 0, -0.165)]
        radii = [0.034, 0.036, 0.04, 0.042, 0.04, 0.036, 0.03, 0.022, 0.012, 0.0]
        shank = BlenderModel.tube(bend, radii, 16)
        ring = BlenderModel.torus(0.05, 0.014, Matrix.Translation((0, 0, 0.01)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
        collar = BlenderModel.cylinder(0.045, 0.05, 20, Matrix.Translation((0, 0, -0.045)), 0.006, top=0.04)
        BlenderModel.model("Hook", [("hook", shank), ("hook", ring), ("hook", collar)])

    @staticmethod
    def plants() -> None:
        """The plants of the garden side by side, each a mesh of its own with its base at its origin and its face toward `-y`: a tulip, a sunflower, a daisy, a shrub and a small tree."""
        points, radii = NodeModels.stem(0.3, 0.02, 0.012)
        cup = BlenderModel.lathe([(0, 0.0), (0.035, 0.008), (0.06, 0.04), (0.064, 0.09), (0.05, 0.13)], 18, rim=0.035, lobes=3)
        bmesh.ops.translate(cup, vec=(0.02, 0, 0.29), verts=cup.verts)
        BlenderModel.model(
            "Tulip",
            [
                ("stem", BlenderModel.tube(points, radii, 8)),
                ("leaf", NodeModels.leaf(0.2, 0.05, Matrix.Translation((0, 0, 0.02)) @ Matrix.Rotation(-1.0, 4, "Y") @ Matrix.Rotation(0.3, 4, "Z"))),
                ("leaf", NodeModels.leaf(0.17, 0.045, Matrix.Translation((0, 0, 0.02)) @ Matrix.Rotation(math.pi + 0.3, 4, "Z") @ Matrix.Rotation(-1.1, 4, "Y"))),
                ("petal", cup),
            ],
        )

        points, radii = NodeModels.stem(1.15, 0.05, 0.022)
        head = Vector((0.05, -0.03, 1.18))
        heart = BlenderModel.lathe([(0, 0.0), (0.1, 0.01), (0.11, 0.035), (0.08, 0.055), (0, 0.065)], 24)
        bmesh.ops.transform(heart, matrix=Matrix.Translation(head) @ Matrix.Rotation(math.radians(80), 4, "X"), verts=heart.verts)
        BlenderModel.model(
            "Sunflower",
            [
                ("stem", BlenderModel.tube(points, radii, 10)),
                ("leaf", NodeModels.leaf(0.24, 0.1, Matrix.Translation((0.01, 0, 0.45)) @ Matrix.Rotation(-0.5, 4, "Y"))),
                ("leaf", NodeModels.leaf(0.22, 0.09, Matrix.Translation((0.02, 0, 0.72)) @ Matrix.Rotation(math.pi, 4, "Z") @ Matrix.Rotation(-0.5, 4, "Y"))),
                ("petal", NodeModels.petal_ring(16, head, 0.15, 0.12, 0.05, 0.15)),
                ("heart", heart),
            ],
        )

        points, radii = NodeModels.stem(0.3, 0.015, 0.009)
        head = Vector((0.015, -0.01, 0.31))
        heart = BlenderModel.lathe([(0, 0.0), (0.028, 0.004), (0.03, 0.014), (0.016, 0.024), (0, 0.027)], 16)
        bmesh.ops.transform(heart, matrix=Matrix.Translation(head) @ Matrix.Rotation(math.radians(80), 4, "X"), verts=heart.verts)
        BlenderModel.model(
            "Daisy",
            [
                ("stem", BlenderModel.tube(points, radii, 8)),
                ("leaf", NodeModels.leaf(0.12, 0.035, Matrix.Translation((0, 0, 0.03)) @ Matrix.Rotation(0.5, 4, "Z") @ Matrix.Rotation(-0.8, 4, "Y"))),
                ("petal", NodeModels.petal_ring(14, head, 0.055, 0.06, 0.022, 0.1)),
                ("heart", heart),
            ],
        )

        BlenderModel.model(
            "Shrub",
            [
                ("darkFoliage", NodeModels.blob(0.25, Matrix.Translation((0, 0, 0.2)) @ Matrix.Diagonal((1, 0.95, 0.85, 1)), 1)),
                ("foliage", NodeModels.blob(0.16, Matrix.Translation((0.12, -0.06, 0.3)), 2)),
                ("foliage", NodeModels.blob(0.14, Matrix.Translation((-0.13, -0.1, 0.27)), 3)),
            ],
        )

        trunk = BlenderModel.tube([(0, 0, 0), (0.01, 0, 0.35), (0.03, 0, 0.7), (0.02, 0, 0.95)], [0.085, 0.07, 0.06, 0.05], 12)
        BlenderModel.model(
            "Tree",
            [
                ("trunk", trunk),
                ("darkFoliage", NodeModels.blob(0.4, Matrix.Translation((0, 0, 1.22)) @ Matrix.Diagonal((1, 0.97, 0.8, 1)), 4)),
                ("foliage", NodeModels.blob(0.26, Matrix.Translation((0.16, -0.12, 1.45)), 5)),
                ("foliage", NodeModels.blob(0.22, Matrix.Translation((-0.2, -0.08, 1.38)), 6)),
            ],
        )

    @staticmethod
    def windmill() -> None:
        """The windmill: an eight-sided tower that narrows on a stone footing, with a door, a window, a wooden band and a round cap, and its sails as a child node in front of the cap that turns around the forward axis."""
        tower = BlenderModel.lathe([(0, 0.22), (0.62, 0.22), (0.56, 1.12), (0.46, 2.17), (0, 2.17)], 8)
        bmesh.ops.rotate(tower, cent=(0, 0, 0), matrix=Matrix.Rotation(math.pi / 8, 3, "Z"), verts=tower.verts)
        footing = BlenderModel.cylinder(0.8, 0.22, 8, Matrix.Translation((0, 0, 0.11)) @ Matrix.Rotation(math.pi / 8, 4, "Z"), 0.02, top=0.76)
        band = BlenderModel.cylinder(0.6, 0.08, 8, Matrix.Translation((0, 0, 1.15)) @ Matrix.Rotation(math.pi / 8, 4, "Z"), 0.012, top=0.6)
        cap = BlenderModel.lathe([(0, 2.13), (0.56, 2.13), (0.56, 2.25), (0.44, 2.52), (0.22, 2.7), (0, 2.75)], 24)
        door = BlenderModel.box((0.32, 0.08, 0.52), 0.025, Matrix.Translation((0, -0.585, 0.48)))
        window = BlenderModel.box((0.22, 0.06, 0.22), 0.02, Matrix.Translation((0, -0.5, 1.6)))
        mill = BlenderModel.model("Mill", [("stone", footing), ("wall", tower), ("wood", band), ("roof", cap), ("door", door), ("window", window)])

        hub = BlenderModel.cylinder(0.1, 0.26, 16, Matrix.Translation((0, 0.03, 0)) @ Matrix.Rotation(math.pi / 2, 4, "X"), 0.015, top=0.08)
        cap_nose = BlenderModel.ball(0.07, Matrix.Translation((0, -0.12, 0)), 12, 8)
        parts = [("wood", hub), ("wood", cap_nose)]
        for blade in range(4):
            turn = Matrix.Rotation(math.tau * blade / 4, 4, "Y")
            parts.append(("wood", BlenderModel.box((0.07, 0.05, 1.5), 0.015, turn @ Matrix.Translation((0, -0.06, 0.8)))))
            parts.append(("cloth", BlenderModel.box((0.34, 0.02, 1.05), 0.008, turn @ Matrix.Translation((0.2, -0.05, 0.95)))))
            parts.append(("wood", BlenderModel.box((0.035, 0.035, 1.05), 0.01, turn @ Matrix.Translation((0.38, -0.06, 0.95)))))
            for rung in range(5):
                parts.append(("wood", BlenderModel.box((0.38, 0.025, 0.025), 0.008, turn @ Matrix.Translation((0.2, -0.07, 0.48 + rung * 0.24)))))
        BlenderModel.model("Sails", parts, Vector((0, -0.62, 2.3)), mill)

    @staticmethod
    def bird() -> None:
        """A small bird that flies along `+y`, which is forward in glTF: a round body, a head with a beak, two wings held a little up and swept back, and a tail."""
        body = BlenderModel.ball(1.0, Matrix.Diagonal((0.06, 0.13, 0.055, 1)), 10, 7)
        head = BlenderModel.ball(0.045, Matrix.Translation((0, 0.11, 0.035)), 8, 6)
        beak = BlenderModel.cylinder(0.018, 0.05, 6, Matrix.Translation((0, 0.17, 0.03)) @ Matrix.Rotation(-math.pi / 2, 4, "X"), top=0.0)
        right = NodeModels.leaf(0.22, 0.1, Matrix.Translation((0.03, -0.01, 0.02)) @ Matrix.Rotation(-0.45, 4, "Z") @ Matrix.Rotation(-0.2, 4, "Y"), 8, 5)
        left = NodeModels.leaf(0.22, 0.1, Matrix.Translation((-0.03, -0.01, 0.02)) @ Matrix.Rotation(math.pi + 0.45, 4, "Z") @ Matrix.Rotation(-0.2, 4, "Y"), 8, 5)
        tail = NodeModels.leaf(0.09, 0.06, Matrix.Translation((0, -0.1, 0.01)) @ Matrix.Rotation(-math.pi / 2, 4, "Z") @ Matrix.Rotation(-0.2, 4, "Y"), 8, 5)
        BlenderModel.model("Bird", [("body", body), ("body", head), ("wing", right), ("wing", left), ("wing", tail), ("beak", beak)])


if __name__ == "__main__":
    NodeModels.main()
