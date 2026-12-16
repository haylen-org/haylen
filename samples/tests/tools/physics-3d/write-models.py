"""Writes the models of the tests of 3D physics into `content/physics-3d/` from Blender, made for the project in the chunky toy style of the samples, in meters.

The file `water.glb` holds the work boat of the sea, whose parts follow the boxes of its collider, and the cargo, the float crate and the iron weight that ride and sink beside it. The file `vehicles.glb` holds the car, its wheel, the motorcycle with its rider and its wheel, the tank with its road wheel, and the motorboat of the pond. Each mesh keeps one primitive for each part that takes its own material, and each material is named after its part, such as `hull` or `deck`, so the tests give the parts their materials by name. Blender runs it without a window, with the folder of the files after `--`:

`blender --background --factory-startup --python samples/tests/tools/physics-3d/write-models.py -- samples/tests/content/physics-3d`

Blender models with `z` up and the exporter writes glTF with `y` up, so the front of a vehicle, `-z` in glTF, is `+y` here, and the side `+z` of glTF is `-y` here. The origin of every model is the origin of the body it draws: the middle of the box of the chassis of a vehicle and the origin of the compound of the boat. Every run writes the same vertices and the same triangles, which the exporter may list in another order.
"""

import itertools
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


class PhysicsModels:
    """Builds the meshes of the models of the tests of 3D physics in Blender and exports each file as GLB."""

    # The angle past which an edge stays sharp, so curved parts shade smooth and their creases stay crisp.
    SHARP_ANGLE = math.radians(40)

    @staticmethod
    def main() -> None:
        """Writes every file into the folder after `--` on the command line."""
        folder = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
        folder.mkdir(parents=True, exist_ok=True)
        for name, builds in (("water", (PhysicsModels.work_boat, PhysicsModels.cargo)), ("vehicles", (PhysicsModels.car, PhysicsModels.motorcycle, PhysicsModels.tank, PhysicsModels.motorboat))):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            for build in builds:
                build()
            PhysicsModels.export(folder / f"{name}.glb")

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
    def model(name: str, parts: list[tuple[str, bmesh.types.BMesh]]) -> bpy.types.Object:
        """Joins the parts, each a closed mesh of one material, into one object at the origin whose faces shade smooth with their sharp edges kept, with one material slot for each material in the order the parts first name it."""
        mesh = bpy.data.meshes.new(name)
        joined = bmesh.new()
        slots: list[str] = []
        for material, part in parts:
            if material not in slots:
                slots.append(material)
                mesh.materials.append(PhysicsModels.material(material))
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
        mesh.set_sharp_from_angle(angle=PhysicsModels.SHARP_ANGLE)
        model = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(model)
        return model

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
    def cylinder(radius: float, depth: float, segments: int, transform: Matrix, bevel: float = 0.0, top: float | None = None) -> bmesh.types.BMesh:
        """A cylinder, or a cone to the radius `top`, standing on `z` around its middle, with flat caps whose rims round by the bevel."""
        part = bmesh.new()
        bmesh.ops.create_cone(part, cap_ends=True, segments=segments, radius1=radius, radius2=radius if top is None else top, depth=depth)
        if bevel > 0:
            rims = [edge for edge in part.edges if len(edge.link_faces) == 2 and edge.calc_face_angle() > math.radians(60)]
            bmesh.ops.bevel(part, geom=rims, offset=bevel, segments=2, affect="EDGES", profile=0.5)
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def rod(start: tuple[float, float, float], end: tuple[float, float, float], radius: float, top: float | None = None, segments: int = 12) -> bmesh.types.BMesh:
        """A rod from one point to the other, a cylinder of the radius or a cone to the radius `top` at the end, whose rims round a little."""
        start, end = Vector(start), Vector(end)
        span = end - start
        turn = span.to_track_quat("Z", "Y").to_matrix().to_4x4()
        return PhysicsModels.cylinder(radius, span.length, segments, Matrix.Translation((start + end) / 2) @ turn, radius * 0.25, top)

    @staticmethod
    def ball(radius: float, transform: Matrix, segments: int = 20, rings: int = 12) -> bmesh.types.BMesh:
        """A sphere placed, turned and stretched by the matrix."""
        part = bmesh.new()
        bmesh.ops.create_uvsphere(part, u_segments=segments, v_segments=rings, radius=radius, matrix=transform)
        return part

    @staticmethod
    def lathe(profile: list[tuple[float, float]], segments: int, transform: Matrix) -> bmesh.types.BMesh:
        """A closed solid of revolution around `z` through the points `(radius, height)` from the bottom up, whose first and last points lie on the axis, placed by the matrix."""
        part = bmesh.new()
        rings = []
        for radius, height in profile:
            if radius == 0:
                rings.append([part.verts.new((0, 0, height))])
                continue
            rings.append([part.verts.new((radius * math.cos(math.tau * step / segments), radius * math.sin(math.tau * step / segments), height)) for step in range(segments)])
        for lower, upper in itertools.pairwise(rings):
            for step in range(segments):
                following = (step + 1) % segments
                if len(lower) == 1:
                    part.faces.new((lower[0], upper[step], upper[following]))
                elif len(upper) == 1:
                    part.faces.new((lower[step], lower[following], upper[0]))
                else:
                    part.faces.new((lower[step], lower[following], upper[following], upper[step]))
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def loft(sections: list[list[Vector]]) -> bmesh.types.BMesh:
        """A closed solid through sections of the same count of points, each a closed outline, with a flat cap at each end."""
        part = bmesh.new()
        rings = [[part.verts.new(point) for point in section] for section in sections]
        count = len(sections[0])
        for lower, upper in itertools.pairwise(rings):
            for step in range(count):
                following = (step + 1) % count
                part.faces.new((lower[step], lower[following], upper[following], upper[step]))
        part.faces.new(list(reversed(rings[0])))
        part.faces.new(rings[-1])
        return part

    @staticmethod
    def rounded_section(along: float, half_width: float, bottom: float, top: float, radius: float, axis: str, corners: int = 4) -> list[Vector]:
        """The outline of a section across the axis `x` or `y` at `along`: a rectangle from `-half_width` to `half_width` and from `bottom` to `top` whose corners round by the radius, counterclockwise seen from the end the axis points to."""
        radius = min(radius, half_width * 0.99, (top - bottom) * 0.49)
        centers = (
            (half_width - radius, bottom + radius, -math.pi / 2),
            (half_width - radius, top - radius, 0.0),
            (-half_width + radius, top - radius, math.pi / 2),
            (-half_width + radius, bottom + radius, math.pi),
        )
        points = []
        for side, height, start in centers:
            for step in range(corners + 1):
                angle = start + (math.pi / 2) * step / corners
                across = side + radius * math.cos(angle)
                up = height + radius * math.sin(angle)
                points.append(Vector((along, across, up)) if axis == "x" else Vector((-across, along, up)))
        return points

    @staticmethod
    def wheel(radius: float, width: float, hub: float, segments: int = 32) -> list[tuple[str, bmesh.types.BMesh]]:
        """A wheel with its axle along `x`: a tire whose shoulders round over a rim, a rim set into it and a hub."""
        turn = Matrix.Rotation(math.pi / 2, 4, "Y")
        half = width / 2
        tire = PhysicsModels.lathe(
            [
                (0, -half),
                (radius * 0.68, -half),
                (radius * 0.9, -half),
                (radius * 0.97, -half * 0.86),
                (radius, -half * 0.55),
                (radius, half * 0.55),
                (radius * 0.97, half * 0.86),
                (radius * 0.9, half),
                (radius * 0.68, half),
                (0, half),
            ],
            segments,
            turn,
        )
        rim = PhysicsModels.lathe([(0, -half * 1.02), (radius * 0.66, -half * 1.02), (radius * 0.66, half * 1.02), (0, half * 1.02)], segments, turn)
        cap = PhysicsModels.lathe([(0, -half * 1.08), (hub, -half * 1.08), (hub * 0.8, -half * 1.16), (0, -half * 1.17)], 16, turn)
        cap_other = PhysicsModels.lathe([(0, half * 1.17), (hub * 0.8, half * 1.16), (hub, half * 1.08), (0, half * 1.08)], 16, turn)
        return [("tire", tire), ("rim", rim), ("hub", cap), ("hub", cap_other)]

    @staticmethod
    def work_boat() -> None:
        """The work boat of the sea along `x`, over the five boxes of its collider: a hull of painted planks between two raised tanks at its ends, the bow tank at `+x` rounded to a prow and the stern tank squared, a floor of planks in the open hold and a rail along each side wall."""
        parts = []
        hull_sections = [PhysicsModels.rounded_section(x, 0.5, -0.25, -0.17, 0.06, "x") for x in (-0.7, 0.7)]
        parts.append(("hull", PhysicsModels.loft(hull_sections)))
        for plank in (-0.3, 0.0, 0.3):
            parts.append(("deck", PhysicsModels.box((1.38, 0.28, 0.03), 0.008, Matrix.Translation((0, plank, -0.16)))))
        for side in (-1, 1):
            parts.append(("hull", PhysicsModels.box((1.42, 0.05, 0.42), 0.015, Matrix.Translation((0, side * 0.475, 0.04)))))
            parts.append(("rail", PhysicsModels.box((1.44, 0.08, 0.05), 0.02, Matrix.Translation((0, side * 0.475, 0.26)))))
        for end in (-1, 1):
            sections = []
            for step in range(9):
                share = step / 8
                x = end * (0.7 + 0.3 * share)
                bow = end > 0
                width = 0.5 * math.sqrt(max(1 - share**2, 0.0)) if bow else 0.5 - 0.04 * share**3
                width = max(width, 0.12)
                bottom = -0.25 + (0.2 if bow else 0.08) * share**2
                sections.append(PhysicsModels.rounded_section(x, width, bottom, 0.43, 0.07, "x"))
            if end < 0:
                sections.reverse()
            parts.append(("hull", PhysicsModels.loft(sections)))
            deck = []
            for step in range(9):
                share = step / 8
                x = end * (0.69 + 0.29 * share)
                width = 0.47 * math.sqrt(max(1 - share**2, 0.0)) if end > 0 else 0.47 - 0.04 * share**3
                deck.append(PhysicsModels.rounded_section(x, max(width, 0.1), 0.42, 0.46, 0.015, "x"))
            if end < 0:
                deck.reverse()
            parts.append(("deck", PhysicsModels.loft(deck)))
        parts.append(("rail", PhysicsModels.cylinder(0.035, 0.08, 16, Matrix.Translation((0.86, 0, 0.5)), 0.008)))
        PhysicsModels.model("WorkBoat", parts)

    @staticmethod
    def cargo() -> None:
        """The cargo of the sea: a crate of planks in a frame for the hold, a float crate of the same kind and an iron weight with a handle, each the size of the box of its body around its middle."""
        for name, size in (("Cargo", 0.3), ("FloatCrate", 0.5)):
            half = size / 2
            bar = size * 0.12
            parts = [("panel", PhysicsModels.box((size * 0.94, size * 0.94, size * 0.94), size * 0.02, Matrix()))]
            for axis in range(3):
                for first in (-1, 1):
                    for second in (-1, 1):
                        offset = [0.0, 0.0, 0.0]
                        offset[(axis + 1) % 3] = first * (half - bar / 2)
                        offset[(axis + 2) % 3] = second * (half - bar / 2)
                        extent = [bar, bar, bar]
                        extent[axis] = size
                        parts.append(("frame", PhysicsModels.box(tuple(extent), bar * 0.25, Matrix.Translation(offset))))
            PhysicsModels.model(name, parts)
        points = [Vector((0.11 * math.cos(math.pi * step / 12), 0, 0.2 + 0.09 * math.sin(math.pi * step / 12))) for step in range(13)]
        rings = []
        for place, center in enumerate(points):
            ahead = (points[min(place + 1, 12)] - points[max(place - 1, 0)]).normalized()
            side = Vector((0, 1, 0))
            normal = ahead.cross(side)
            rings.append([center + (side * math.cos(math.tau * step / 10) + normal * math.sin(math.tau * step / 10)) * 0.018 for step in range(10)])
        handle = PhysicsModels.loft(rings)
        PhysicsModels.model("Weight", [("iron", PhysicsModels.lathe([(0, -0.2), (0.17, -0.2), (0.2, -0.17), (0.2, 0.1), (0.16, 0.2), (0, 0.2)], 32, Matrix())), ("iron", handle)])

    @staticmethod
    def car() -> None:
        """The car, a hatchback of 4.2 meters facing `+y` around the middle of the box of its chassis: a body whose nose and tail round down, a fender over each wheel, a cabin of glass under its roof with its pillars, lights at both ends and bumpers, with its wheel as a model of its own, whose middle sits 0.29 meters under the middle of the chassis at 0.8 meters to each side and 1.35 meters ahead and behind."""
        parts = []
        sections = []
        for step in range(13):
            share = step / 12
            nose = max(0.0, (share - 0.82) / 0.18)
            tail = max(0.0, (0.1 - share) / 0.1)
            sections.append(
                PhysicsModels.rounded_section(-2.1 + 4.2 * share, 0.76 - 0.05 * nose**2 - 0.03 * tail**2, -0.22 + 0.06 * nose**2 + 0.05 * tail**2, 0.3 - 0.16 * nose**1.5 - 0.02 * tail, 0.12, "y")
            )
        parts.append(("paint", PhysicsModels.loft(sections)))
        for axle in (-1.35, 1.35):
            for side in (-1, 1):
                parts.append(("paint", PhysicsModels.arc_band(Vector((side * 0.8, axle, -0.29)), 0.39, 0.09, 0.28, 0.0, math.pi)))
        cabin = []
        roof = []
        for step in range(11):
            y = -1.95 + 3.1 * step / 10
            height = min(0.84, 0.32 + 1.2 * (y + 1.95), 0.32 + 0.62 * (1.15 - y))
            cabin.append(PhysicsModels.rounded_section(y, 0.68, 0.26, max(height, 0.34), 0.1, "y"))
        parts.append(("glass", PhysicsModels.loft(cabin)))
        for step in range(9):
            share = step / 8
            edge = abs(share - 0.5) * 2
            roof.append(PhysicsModels.rounded_section(-1.52 + 1.78 * share, 0.67 - 0.03 * edge**4, 0.8, 0.92 - 0.03 * edge**3, 0.06, "y"))
        parts.append(("paint", PhysicsModels.loft(roof)))
        for side in (-1, 1):
            parts.append(("paint", PhysicsModels.box((0.06, 0.12, 0.56), 0.025, Matrix.Translation((side * 0.66, -0.35, 0.58)))))
            parts.append(("light", PhysicsModels.box((0.4, 0.08, 0.12), 0.03, Matrix.Translation((side * 0.48, 2.06, 0.1)))))
            parts.append(("tail", PhysicsModels.box((0.36, 0.06, 0.12), 0.025, Matrix.Translation((side * 0.52, -2.09, 0.18)))))
        for end in (-1, 1):
            parts.append(("trim", PhysicsModels.box((1.6, 0.16, 0.16), 0.06, Matrix.Translation((0, end * 2.1, -0.16)))))
        PhysicsModels.model("Car", parts)
        PhysicsModels.model("CarWheel", PhysicsModels.wheel(0.33, 0.22, 0.09))

    @staticmethod
    def arc_band(center: Vector, radius: float, thickness: float, width: float, start: float, end: float, segments: int = 16) -> bmesh.types.BMesh:
        """A curved band around an axle along `x` through the center, such as a fender over a wheel: a closed solid from the radius outward by the thickness and the width wide along the axle, from the angle `start` to `end` around the axle, where 0 points to `+y` and a quarter turn up."""
        sections = []
        for step in range(segments + 1):
            angle = start + (end - start) * step / segments
            inner = Vector((0, math.cos(angle), math.sin(angle))) * radius
            outer = Vector((0, math.cos(angle), math.sin(angle))) * (radius + thickness)
            half = Vector((width / 2, 0, 0))
            sections.append([center + inner - half, center + outer - half, center + outer + half, center + inner + half])
        return PhysicsModels.loft(sections)

    @staticmethod
    def motorcycle() -> None:
        """The motorcycle facing `+y` over the box of its chassis of 0.4 by 1.6 by 0.6 meters, with its rider: a frame and an engine between the wheels, a tank, a seat, a fork that leans back from the front axle to the handlebar, a swingarm to the rear axle, fenders over both wheels and the rider leaning over the tank with the hands on the handlebar and the boots on the pegs, with its wheel as a model of its own, whose middle sits 0.3 meters under the middle of the chassis and 0.75 meters ahead and behind."""
        parts = []
        parts.append(("engine", PhysicsModels.box((0.3, 0.5, 0.36), 0.06, Matrix.Translation((0, 0.05, -0.12)))))
        parts.append(("paint", PhysicsModels.box((0.34, 0.52, 0.24), 0.1, Matrix.Translation((0, 0.18, 0.2)) @ Matrix.Rotation(-0.12, 4, "X"))))
        parts.append(("seat", PhysicsModels.box((0.28, 0.6, 0.1), 0.045, Matrix.Translation((0, -0.38, 0.22)) @ Matrix.Rotation(0.06, 4, "X"))))
        parts.append(("paint", PhysicsModels.box((0.26, 0.42, 0.14), 0.06, Matrix.Translation((0, -0.62, 0.12)) @ Matrix.Rotation(0.25, 4, "X"))))
        parts.append(("metal", PhysicsModels.rod((0, 0.52, 0.4), (0, 0.12, 0.02), 0.035)))
        parts.append(("metal", PhysicsModels.rod((0, 0.52, 0.32), (0, 0.5, 0.46), 0.045)))
        parts.append(("metal", PhysicsModels.rod((-0.3, 0.5, 0.44), (0.3, 0.5, 0.44), 0.02)))
        parts.append(("light", PhysicsModels.cylinder(0.08, 0.06, 20, Matrix.Translation((0, 0.6, 0.3)) @ Matrix.Rotation(-math.pi / 2, 4, "X"), 0.012)))
        parts.append(("paint", PhysicsModels.arc_band(Vector((0, 0.75, -0.3)), 0.36, 0.025, 0.15, 0.3, 2.0)))
        parts.append(("paint", PhysicsModels.arc_band(Vector((0, -0.75, -0.3)), 0.36, 0.025, 0.16, 1.2, 2.7)))
        parts.append(("metal", PhysicsModels.rod((0.1, -0.2, -0.12), (0.12, -0.85, 0.0), 0.04, 0.05)))
        for side in (-1, 1):
            parts.append(("metal", PhysicsModels.rod((side * 0.085, 0.75, -0.3), (side * 0.085, 0.53, 0.36), 0.025)))
            parts.append(("metal", PhysicsModels.rod((side * 0.11, -0.12, -0.16), (side * 0.11, -0.75, -0.3), 0.03)))
            parts.append(("metal", PhysicsModels.rod((side * 0.2, 0.08, -0.16), (side * 0.27, 0.08, -0.16), 0.015)))
        parts.append(("rider", PhysicsModels.ball(0.2, Matrix.Translation((0, -0.16, 0.56)) @ Matrix.Rotation(-0.55, 4, "X") @ Matrix.Diagonal((0.95, 0.75, 1.45, 1)))))
        parts.append(("helmet", PhysicsModels.ball(0.15, Matrix.Translation((0, 0.08, 0.92)) @ Matrix.Diagonal((0.9, 1.1, 1.0, 1)))))
        parts.append(("glass", PhysicsModels.ball(0.1, Matrix.Translation((0, 0.18, 0.92)) @ Matrix.Diagonal((1.15, 0.5, 0.6, 1)))))
        for side in (-1, 1):
            shoulder, hand = (side * 0.17, 0.0, 0.74), (side * 0.28, 0.48, 0.45)
            elbow = (side * 0.26, 0.24, 0.66)
            hip, knee, ankle = (side * 0.12, -0.3, 0.34), (side * 0.2, 0.1, 0.3), (side * 0.22, 0.06, -0.1)
            parts.append(("rider", PhysicsModels.rod(shoulder, elbow, 0.055, 0.05)))
            parts.append(("rider", PhysicsModels.rod(elbow, hand, 0.05, 0.042)))
            parts.append(("rider", PhysicsModels.rod(hip, knee, 0.075, 0.062)))
            parts.append(("rider", PhysicsModels.rod(knee, ankle, 0.06, 0.05)))
            parts.append(("boot", PhysicsModels.box((0.1, 0.24, 0.1), 0.035, Matrix.Translation((side * 0.22, 0.1, -0.15)))))
        PhysicsModels.model("Motorcycle", parts)
        PhysicsModels.model("MotorcycleWheel", PhysicsModels.wheel(0.32, 0.13, 0.06))

    @staticmethod
    def tank() -> None:
        """The tank facing `+y` over the box of its hull of 3.4 by 6.4 by 1.0 meters: a hull with sloped plates at the front and back, a track on each side over its road wheels, mudguards, a turret and its gun, with a road wheel as a model of its own."""
        parts = []
        hull = []
        for step in range(9):
            share = step / 8
            y = -3.1 + 6.2 * share
            front = max(0.0, (share - 0.8) / 0.2)
            back = max(0.0, (0.12 - share) / 0.12)
            hull.append(PhysicsModels.rounded_section(y, 1.18, -0.35 + 0.35 * front + 0.2 * back, 0.5 - 0.12 * front**1.2, 0.08, "y"))
        parts.append(("paint", PhysicsModels.loft(hull)))
        for side in (-1, 1):
            track = []
            for step in range(25):
                share = step / 24
                y = -3.0 + 6.0 * share
                lift = 0.3 * max(0.0, (abs(share - 0.5) - 0.38) / 0.12) ** 1.6
                track.append(PhysicsModels.rounded_section(y, 0.26, -0.98 + lift, 0.05 - lift * 0.25, 0.05, "y"))
            for points in track:
                for point in points:
                    point.x += side * 1.45
            parts.append(("track", PhysicsModels.loft(track)))
            parts.append(("paint", PhysicsModels.box((0.62, 6.3, 0.06), 0.02, Matrix.Translation((side * 1.42, 0, 0.12)))))
        turret = PhysicsModels.lathe([(0, 0.5), (1.0, 0.5), (1.05, 0.62), (0.95, 0.9), (0.75, 0.98), (0, 0.98)], 40, Matrix.Translation((0, -0.3, 0)) @ Matrix.Diagonal((1.0, 1.2, 1, 1)))
        parts.append(("paint", turret))
        parts.append(("metal", PhysicsModels.cylinder(0.1, 3.0, 20, Matrix.Translation((0, 2.4, 0.74)) @ Matrix.Rotation(-math.pi / 2, 4, "X"), 0.02)))
        parts.append(("metal", PhysicsModels.cylinder(0.16, 0.5, 20, Matrix.Translation((0, 1.05, 0.74)) @ Matrix.Rotation(-math.pi / 2, 4, "X"), 0.03)))
        parts.append(("paint", PhysicsModels.cylinder(0.3, 0.18, 24, Matrix.Translation((0.45, -0.75, 1.06)), 0.04)))
        PhysicsModels.model("Tank", parts)
        PhysicsModels.model("TankWheel", PhysicsModels.wheel(0.4, 0.42, 0.12))

    @staticmethod
    def motorboat() -> None:
        """The motorboat of the pond facing `+y`, 4 meters long and 1.6 meters wide: a hull of round chines that rises to a sharp bow, a deck over the bow, an open cockpit between the gunwales and the transom, a windscreen, two benches and an outboard motor at the stern, around the middle of the box of its body."""
        parts = []
        sections = []
        gunwales: dict[int, list[list[Vector]]] = {-1: [], 1: []}
        for step in range(17):
            share = step / 16
            y = -2.0 + 4.0 * share
            bow = max(0.0, (share - 0.55) / 0.45)
            width = 0.8 * math.sqrt(max(1.0 - bow**2.2, 0.0)) if bow > 0 else 0.8 - 0.04 * (1 - share / 0.55) ** 2
            width = max(width, 0.03)
            keel = -0.35 + 0.3 * bow**2
            sheer = 0.28 + 0.08 * bow
            deck = sheer if y > 0.4 else 0.02
            ring = []
            for corner in range(9):
                angle = math.pi * corner / 8
                across = -width * math.cos(angle)
                deadrise = (1 - math.sin(angle)) ** 0.8
                ring.append(Vector((across, y, keel + (0.17 + 0.05 * bow) * deadrise)))
            for corner in range(1, 8):
                angle = math.pi * (8 - corner) / 8
                ring.append(Vector((-width * math.cos(angle) * 0.96, y, deck)))
            sections.append(ring)
            if y <= 0.5:
                for side in (-1, 1):
                    outer, inner = side * width, side * (width - 0.07)
                    gunwales[side].append([Vector((outer, y, 0.0)), Vector((outer, y, sheer)), Vector((inner, y, sheer)), Vector((inner, y, 0.0))])
        parts.append(("hull", PhysicsModels.loft(sections)))
        for strip in gunwales.values():
            parts.append(("hull", PhysicsModels.loft(strip)))
        parts.append(("hull", PhysicsModels.box((1.5, 0.07, 0.28), 0.02, Matrix.Translation((0, -1.965, 0.14)))))
        deck = []
        for step in range(9):
            share = step / 8
            y = 0.4 + 1.55 * share
            bow = max(0.0, ((y + 2.0) / 4.0 - 0.55) / 0.45)
            width = 0.76 * math.sqrt(max(1.0 - bow**2.2, 0.0))
            deck.append(PhysicsModels.rounded_section(y, max(width, 0.04), 0.3, 0.36 + 0.08 * share, 0.02, "y"))
        parts.append(("deck", PhysicsModels.loft(deck)))
        parts.append(("glass", PhysicsModels.box((1.2, 0.05, 0.36), 0.02, Matrix.Translation((0, 0.32, 0.52)) @ Matrix.Rotation(-0.45, 4, "X"))))
        for y in (-0.3, -1.1):
            parts.append(("seat", PhysicsModels.box((1.1, 0.42, 0.14), 0.05, Matrix.Translation((0, y, 0.1)))))
            parts.append(("seat", PhysicsModels.box((1.1, 0.1, 0.3), 0.04, Matrix.Translation((0, y - 0.2, 0.28)) @ Matrix.Rotation(0.2, 4, "X"))))
        parts.append(("motor", PhysicsModels.box((0.32, 0.4, 0.5), 0.08, Matrix.Translation((0, -2.12, 0.42)))))
        parts.append(("motor", PhysicsModels.box((0.12, 0.16, 0.6), 0.04, Matrix.Translation((0, -2.12, -0.05)))))
        PhysicsModels.model("Motorboat", parts)


if __name__ == "__main__":
    PhysicsModels.main()
