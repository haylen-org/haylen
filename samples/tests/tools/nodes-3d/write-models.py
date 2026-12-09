"""Writes the models of the tests of 3D nodes into `content/nodes-3d/` from Blender, made for the project in the chunky toy style of the samples.

The files are the hook of the tower crane, the plants of the garden, the windmill with its sails as a node of their own and the bird of the flock. Each mesh keeps one primitive for each part that takes its own material, and each material is named after its part, such as `petal` or `stem`, so the tests give the parts their materials by name. Blender runs it without a window, with the folder of the files after `--`:

`/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python samples/tests/tools/nodes-3d/write-models.py -- samples/tests/content/nodes-3d`

Blender models with `z` up and the exporter writes glTF with `y` up, so the front of a model, `+z` in glTF, is `-y` here, and its forward, `-z` in glTF, is `+y` here. Every run writes the same vertices and the same triangles, which the exporter may list in another order.
"""

import itertools
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


class NodeModels:
    """Builds the meshes of the models of the tests of 3D nodes in Blender and exports each model as a GLB file."""

    # The angle past which an edge stays sharp, so curved parts shade smooth and their creases stay crisp.
    SHARP_ANGLE = math.radians(40)

    @staticmethod
    def main() -> None:
        """Writes every model into the folder after `--` on the command line."""
        folder = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
        folder.mkdir(parents=True, exist_ok=True)
        for name, build in (("crane-hook", NodeModels.hook), ("plants", NodeModels.plants), ("windmill", NodeModels.windmill), ("bird", NodeModels.bird)):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            build()
            NodeModels.export(folder / f"{name}.glb")

    @staticmethod
    def export(path: Path) -> None:
        """Exports the scene as one GLB file with normals and materials, and nothing else of the scene."""
        bpy.ops.export_scene.gltf(
            filepath=str(path),
            export_format="GLB",
            export_yup=True,
            export_apply=True,
            export_texcoords=False,
            export_normals=True,
            export_tangents=False,
            export_materials="EXPORT",
            export_cameras=False,
            export_lights=False,
            export_animations=False,
            export_extras=False,
        )

    @staticmethod
    def material(name: str) -> bpy.types.Material:
        """The material of a part, named after it, whose color the tests choose."""
        found = bpy.data.materials.get(name)
        return found if found else bpy.data.materials.new(name)

    @staticmethod
    def model(name: str, parts: list[tuple[str, bmesh.types.BMesh]], location: Vector = None, parent: bpy.types.Object = None) -> bpy.types.Object:
        """Joins the parts, each a mesh of one material, into one object whose faces shade smooth with their sharp edges kept, with one material slot for each material in the order the parts first name it."""
        mesh = bpy.data.meshes.new(name)
        joined = bmesh.new()
        slots: list[str] = []
        for material, part in parts:
            if material not in slots:
                slots.append(material)
                mesh.materials.append(NodeModels.material(material))
            for face in part.faces:
                face.material_index = slots.index(material)
            scratch = bpy.data.meshes.new("part")
            part.to_mesh(scratch)
            joined.from_mesh(scratch)
            bpy.data.meshes.remove(scratch)
            part.free()
        bmesh.ops.recalc_face_normals(joined, faces=joined.faces)
        bmesh.ops.triangulate(joined, faces=joined.faces, quad_method="FIXED", ngon_method="EAR_CLIP")
        joined.to_mesh(mesh)
        joined.free()
        for polygon in mesh.polygons:
            polygon.use_smooth = True
        mesh.set_sharp_from_angle(angle=NodeModels.SHARP_ANGLE)
        model = bpy.data.objects.new(name, mesh)
        model.location = location if location else Vector((0, 0, 0))
        model.parent = parent
        bpy.context.scene.collection.objects.link(model)
        return model

    @staticmethod
    def lathe(profile: list[tuple[float, float]], segments: int, rim: float = 0.0, lobes: int = 0) -> bmesh.types.BMesh:
        """A solid of revolution around `z` through the points `(radius, height)` from the bottom up, closed at each end whose radius is 0, whose top ring rises by `rim` at each of its `lobes`, as the petals of a cup."""
        part = bmesh.new()
        rings = []
        for place, (radius, height) in enumerate(profile):
            last = place == len(profile) - 1
            if radius == 0:
                rings.append([part.verts.new((0, 0, height))])
                continue
            ring = []
            for segment in range(segments):
                angle = math.tau * segment / segments
                lift = rim * max(0.0, math.cos(lobes * angle)) ** 2 if last and lobes else 0.0
                ring.append(part.verts.new((radius * math.cos(angle), radius * math.sin(angle), height + lift)))
            rings.append(ring)
        for lower, upper in itertools.pairwise(rings):
            for segment in range(segments):
                following = (segment + 1) % segments
                if len(lower) == 1:
                    part.faces.new((lower[0], upper[segment], upper[following]))
                elif len(upper) == 1:
                    part.faces.new((lower[segment], lower[following], upper[0]))
                else:
                    part.faces.new((lower[segment], lower[following], upper[following], upper[segment]))
        return part

    @staticmethod
    def tube(points: list[tuple[float, float, float]], radii: list[float], sides: int) -> bmesh.types.BMesh:
        """A tube through the points with a radius at each, closed by a cap at each end or by a point where the radius is 0, its rings turned along the path without twisting."""
        part = bmesh.new()
        path, radii = NodeModels.smooth(points, radii)
        normal = None
        rings = []
        for place, center in enumerate(path):
            ahead = path[min(place + 1, len(path) - 1)] - path[max(place - 1, 0)]
            ahead.normalize()
            if normal is None:
                helper = Vector((0, 0, 1)) if abs(ahead.z) < 0.9 else Vector((1, 0, 0))
                normal = ahead.cross(helper).normalized()
            normal = (normal - ahead * normal.dot(ahead)).normalized()
            binormal = ahead.cross(normal)
            if radii[place] == 0:
                rings.append([part.verts.new(center)])
                continue
            ring = []
            for side in range(sides):
                angle = math.tau * side / sides
                ring.append(part.verts.new(center + (normal * math.cos(angle) + binormal * math.sin(angle)) * radii[place]))
            rings.append(ring)
        for lower, upper in itertools.pairwise(rings):
            for side in range(sides):
                following = (side + 1) % sides
                if len(lower) == 1:
                    part.faces.new((lower[0], upper[following], upper[side]))
                elif len(upper) == 1:
                    part.faces.new((lower[side], lower[following], upper[0]))
                else:
                    part.faces.new((lower[side], lower[following], upper[following], upper[side]))
        for ring in (rings[0], rings[-1]):
            if len(ring) > 1:
                part.faces.new(ring)
        return part

    @staticmethod
    def smooth(points: list[tuple[float, float, float]], radii: list[float]) -> tuple[list[Vector], list[float]]:
        """The points of a Catmull-Rom curve through the points, four for each span, with the radii between them, so a bent tube shows no corners."""
        given = [Vector(point) for point in points]
        path, between = [given[0]], [radii[0]]
        for place in range(len(given) - 1):
            before, start, end, after = given[max(place - 1, 0)], given[place], given[place + 1], given[min(place + 2, len(given) - 1)]
            for step in range(1, 5):
                share = step / 4
                path.append(0.5 * (2 * start + (end - before) * share + (2 * before - 5 * start + 4 * end - after) * share**2 + (3 * start - before - 3 * end + after) * share**3))
                between.append(radii[place] + (radii[place + 1] - radii[place]) * share)
        return path, between

    @staticmethod
    def ball(radius: float, transform: Matrix, segments: int = 16, rings: int = 10) -> bmesh.types.BMesh:
        """A sphere placed, turned and stretched by the matrix."""
        part = bmesh.new()
        bmesh.ops.create_uvsphere(part, u_segments=segments, v_segments=rings, radius=radius, matrix=transform)
        return part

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
    def box(size: tuple[float, float, float], bevel: float, transform: Matrix) -> bmesh.types.BMesh:
        """A box of the size whose edges round by the bevel, placed by the matrix."""
        part = bmesh.new()
        bmesh.ops.create_cube(part, size=1.0)
        bmesh.ops.scale(part, vec=Vector(size), verts=part.verts)
        bmesh.ops.bevel(part, geom=list(part.edges), offset=bevel, segments=3, affect="EDGES", profile=0.5)
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def cone(bottom: float, top: float, depth: float, segments: int, transform: Matrix, bevel: float = 0.0) -> bmesh.types.BMesh:
        """A cylinder or a cone standing on `z` around its middle, with flat caps whose rims round by the bevel."""
        part = bmesh.new()
        bmesh.ops.create_cone(part, cap_ends=True, segments=segments, radius1=bottom, radius2=top, depth=depth)
        if bevel > 0:
            rims = [edge for edge in part.edges if len(edge.link_faces) == 2 and edge.calc_face_angle() > math.radians(60)]
            bmesh.ops.bevel(part, geom=rims, offset=bevel, segments=2, affect="EDGES", profile=0.5)
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def leaf(length: float, width: float, transform: Matrix, segments: int = 12, rings: int = 8) -> bmesh.types.BMesh:
        """A leaf: a flat oval along `+x` that curls up toward its tip, thick enough to cast a shadow."""
        part = NodeModels.ball(0.5, Matrix.Diagonal((length, width, width * 0.18, 1)) @ Matrix.Translation((0.5, 0, 0)), segments, rings)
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
            petal = NodeModels.ball(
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
        shank = NodeModels.tube(bend, radii, 16)
        ring = NodeModels.torus(0.05, 0.014, Matrix.Translation((0, 0, 0.01)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
        collar = NodeModels.cone(0.045, 0.04, 0.05, 20, Matrix.Translation((0, 0, -0.045)), 0.006)
        NodeModels.model("Hook", [("hook", shank), ("hook", ring), ("hook", collar)])

    @staticmethod
    def torus(radius: float, tube: float, transform: Matrix) -> bmesh.types.BMesh:
        """A ring of the radius around `z` with a round section of the radius `tube`, placed by the matrix."""
        points = [(radius * math.cos(math.tau * step / 32), radius * math.sin(math.tau * step / 32), 0) for step in range(32)]
        part = bmesh.new()
        rings = []
        for step, point in enumerate(points):
            angle = math.tau * step / 32
            out = Vector((math.cos(angle), math.sin(angle), 0))
            ring = [part.verts.new(Vector(point) + (out * math.cos(math.tau * side / 10) + Vector((0, 0, 1)) * math.sin(math.tau * side / 10)) * tube) for side in range(10)]
            rings.append(ring)
        for step in range(32):
            lower, upper = rings[step], rings[(step + 1) % 32]
            for side in range(10):
                following = (side + 1) % 10
                part.faces.new((lower[side], upper[side], upper[following], lower[following]))
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def plants() -> None:
        """The plants of the garden side by side, each a mesh of its own with its base at its origin and its face toward `-y`: a tulip, a sunflower, a daisy, a shrub and a small tree."""
        points, radii = NodeModels.stem(0.3, 0.02, 0.012)
        cup = NodeModels.lathe([(0, 0.0), (0.035, 0.008), (0.06, 0.04), (0.064, 0.09), (0.05, 0.13)], 18, 0.035, 3)
        bmesh.ops.translate(cup, vec=(0.02, 0, 0.29), verts=cup.verts)
        NodeModels.model(
            "Tulip",
            [
                ("stem", NodeModels.tube(points, radii, 8)),
                ("leaf", NodeModels.leaf(0.2, 0.05, Matrix.Translation((0, 0, 0.02)) @ Matrix.Rotation(-1.0, 4, "Y") @ Matrix.Rotation(0.3, 4, "Z"))),
                ("leaf", NodeModels.leaf(0.17, 0.045, Matrix.Translation((0, 0, 0.02)) @ Matrix.Rotation(math.pi + 0.3, 4, "Z") @ Matrix.Rotation(-1.1, 4, "Y"))),
                ("petal", cup),
            ],
        )

        points, radii = NodeModels.stem(1.15, 0.05, 0.022)
        head = Vector((0.05, -0.03, 1.18))
        heart = NodeModels.lathe([(0, 0.0), (0.1, 0.01), (0.11, 0.035), (0.08, 0.055), (0, 0.065)], 24)
        bmesh.ops.transform(heart, matrix=Matrix.Translation(head) @ Matrix.Rotation(math.radians(80), 4, "X"), verts=heart.verts)
        NodeModels.model(
            "Sunflower",
            [
                ("stem", NodeModels.tube(points, radii, 10)),
                ("leaf", NodeModels.leaf(0.24, 0.1, Matrix.Translation((0.01, 0, 0.45)) @ Matrix.Rotation(-0.5, 4, "Y"))),
                ("leaf", NodeModels.leaf(0.22, 0.09, Matrix.Translation((0.02, 0, 0.72)) @ Matrix.Rotation(math.pi, 4, "Z") @ Matrix.Rotation(-0.5, 4, "Y"))),
                ("petal", NodeModels.petal_ring(16, head, 0.15, 0.12, 0.05, 0.15)),
                ("heart", heart),
            ],
        )

        points, radii = NodeModels.stem(0.3, 0.015, 0.009)
        head = Vector((0.015, -0.01, 0.31))
        heart = NodeModels.lathe([(0, 0.0), (0.028, 0.004), (0.03, 0.014), (0.016, 0.024), (0, 0.027)], 16)
        bmesh.ops.transform(heart, matrix=Matrix.Translation(head) @ Matrix.Rotation(math.radians(80), 4, "X"), verts=heart.verts)
        NodeModels.model(
            "Daisy",
            [
                ("stem", NodeModels.tube(points, radii, 8)),
                ("leaf", NodeModels.leaf(0.12, 0.035, Matrix.Translation((0, 0, 0.03)) @ Matrix.Rotation(0.5, 4, "Z") @ Matrix.Rotation(-0.8, 4, "Y"))),
                ("petal", NodeModels.petal_ring(14, head, 0.055, 0.06, 0.022, 0.1)),
                ("heart", heart),
            ],
        )

        NodeModels.model(
            "Shrub",
            [
                ("darkFoliage", NodeModels.blob(0.25, Matrix.Translation((0, 0, 0.2)) @ Matrix.Diagonal((1, 0.95, 0.85, 1)), 1)),
                ("foliage", NodeModels.blob(0.16, Matrix.Translation((0.12, -0.06, 0.3)), 2)),
                ("foliage", NodeModels.blob(0.14, Matrix.Translation((-0.13, -0.1, 0.27)), 3)),
            ],
        )

        trunk = NodeModels.tube([(0, 0, 0), (0.01, 0, 0.35), (0.03, 0, 0.7), (0.02, 0, 0.95)], [0.085, 0.07, 0.06, 0.05], 12)
        NodeModels.model(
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
        tower = NodeModels.lathe([(0, 0.22), (0.62, 0.22), (0.56, 1.12), (0.46, 2.17), (0, 2.17)], 8)
        bmesh.ops.rotate(tower, cent=(0, 0, 0), matrix=Matrix.Rotation(math.pi / 8, 3, "Z"), verts=tower.verts)
        footing = NodeModels.cone(0.8, 0.76, 0.22, 8, Matrix.Translation((0, 0, 0.11)) @ Matrix.Rotation(math.pi / 8, 4, "Z"), 0.02)
        band = NodeModels.cone(0.6, 0.6, 0.08, 8, Matrix.Translation((0, 0, 1.15)) @ Matrix.Rotation(math.pi / 8, 4, "Z"), 0.012)
        cap = NodeModels.lathe([(0, 2.13), (0.56, 2.13), (0.56, 2.25), (0.44, 2.52), (0.22, 2.7), (0, 2.75)], 24)
        door = NodeModels.box((0.32, 0.08, 0.52), 0.025, Matrix.Translation((0, -0.585, 0.48)))
        window = NodeModels.box((0.22, 0.06, 0.22), 0.02, Matrix.Translation((0, -0.5, 1.6)))
        mill = NodeModels.model("Mill", [("stone", footing), ("wall", tower), ("wood", band), ("roof", cap), ("door", door), ("window", window)])

        hub = NodeModels.cone(0.1, 0.08, 0.26, 16, Matrix.Translation((0, 0.03, 0)) @ Matrix.Rotation(math.pi / 2, 4, "X"), 0.015)
        cap_nose = NodeModels.ball(0.07, Matrix.Translation((0, -0.12, 0)), 12, 8)
        parts = [("wood", hub), ("wood", cap_nose)]
        for blade in range(4):
            turn = Matrix.Rotation(math.tau * blade / 4, 4, "Y")
            parts.append(("wood", NodeModels.box((0.07, 0.05, 1.5), 0.015, turn @ Matrix.Translation((0, -0.06, 0.8)))))
            parts.append(("cloth", NodeModels.box((0.34, 0.02, 1.05), 0.008, turn @ Matrix.Translation((0.2, -0.05, 0.95)))))
            parts.append(("wood", NodeModels.box((0.035, 0.035, 1.05), 0.01, turn @ Matrix.Translation((0.38, -0.06, 0.95)))))
            for rung in range(5):
                parts.append(("wood", NodeModels.box((0.38, 0.025, 0.025), 0.008, turn @ Matrix.Translation((0.2, -0.07, 0.48 + rung * 0.24)))))
        NodeModels.model("Sails", parts, Vector((0, -0.62, 2.3)), mill)

    @staticmethod
    def bird() -> None:
        """A small bird that flies along `+y`, which is forward in glTF: a round body, a head with a beak, two wings held a little up and swept back, and a tail."""
        body = NodeModels.ball(1.0, Matrix.Diagonal((0.06, 0.13, 0.055, 1)), 10, 7)
        head = NodeModels.ball(0.045, Matrix.Translation((0, 0.11, 0.035)), 8, 6)
        beak = NodeModels.cone(0.018, 0.0, 0.05, 6, Matrix.Translation((0, 0.17, 0.03)) @ Matrix.Rotation(-math.pi / 2, 4, "X"))
        right = NodeModels.leaf(0.22, 0.1, Matrix.Translation((0.03, -0.01, 0.02)) @ Matrix.Rotation(-0.45, 4, "Z") @ Matrix.Rotation(-0.2, 4, "Y"), 8, 5)
        left = NodeModels.leaf(0.22, 0.1, Matrix.Translation((-0.03, -0.01, 0.02)) @ Matrix.Rotation(math.pi + 0.45, 4, "Z") @ Matrix.Rotation(-0.2, 4, "Y"), 8, 5)
        tail = NodeModels.leaf(0.09, 0.06, Matrix.Translation((0, -0.1, 0.01)) @ Matrix.Rotation(-math.pi / 2, 4, "Z") @ Matrix.Rotation(-0.2, 4, "Y"), 8, 5)
        NodeModels.model("Bird", [("body", body), ("body", head), ("wing", right), ("wing", left), ("wing", tail), ("beak", beak)])


if __name__ == "__main__":
    NodeModels.main()
