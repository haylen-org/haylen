import itertools
import math
import sys
from collections.abc import Callable
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


class BlenderModel:
    """Builds the models of the samples in Blender from closed parts, each of one material, and exports them as GLB files, in meters with `z` up, which the exporter turns to the `y` up of glTF.

    A script of a sample imports it when Blender runs it with `--python-use-system-env` and the folder `tools` in `PYTHONPATH`.
    """

    # The angle past which an edge stays sharp, so curved parts shade smooth and their creases stay crisp.
    SHARP_ANGLE = math.radians(40)

    @staticmethod
    def write(files: dict[str, tuple[Callable[[], None], ...]]) -> None:
        """Writes a GLB file for each name into the folder after `--` on the command line, with the models that its functions build in an empty scene."""
        folder = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
        folder.mkdir(parents=True, exist_ok=True)
        for name, builds in files.items():
            bpy.ops.wm.read_factory_settings(use_empty=True)
            for build in builds:
                build()
            BlenderModel.export(folder / f"{name}.glb")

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
    def model(name: str, parts: list[tuple[str, bmesh.types.BMesh]], location: Vector | None = None, parent: bpy.types.Object | None = None) -> bpy.types.Object:
        """Joins the parts, each a closed mesh of one material, into one object whose faces shade smooth with their sharp edges kept, with one material slot for each material in the order the parts first name it."""
        mesh = bpy.data.meshes.new(name)
        joined = bmesh.new()
        slots: list[str] = []
        for material, part in parts:
            if material not in slots:
                slots.append(material)
                mesh.materials.append(BlenderModel.material(material))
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
        mesh.set_sharp_from_angle(angle=BlenderModel.SHARP_ANGLE)
        model = bpy.data.objects.new(name, mesh)
        model.location = location if location else Vector((0, 0, 0))
        model.parent = parent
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
        return BlenderModel.cylinder(radius, span.length, segments, Matrix.Translation((start + end) / 2) @ turn, radius * 0.25, top)

    @staticmethod
    def ball(radius: float, transform: Matrix, segments: int = 20, rings: int = 12) -> bmesh.types.BMesh:
        """A sphere placed, turned and stretched by the matrix."""
        part = bmesh.new()
        bmesh.ops.create_uvsphere(part, u_segments=segments, v_segments=rings, radius=radius, matrix=transform)
        return part

    @staticmethod
    def lathe(profile: list[tuple[float, float]], segments: int, transform: Matrix | None = None, rim: float = 0.0, lobes: int = 0) -> bmesh.types.BMesh:
        """A solid of revolution around `z` through the points `(radius, height)` from the bottom up, closed at each end whose radius is 0 and placed by the matrix, whose top ring rises by `rim` at each of its `lobes`, as the petals of a cup."""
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
        if transform is not None:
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
    def tube(points: list[tuple[float, float, float]], radii: list[float], sides: int, steps: int = 4) -> bmesh.types.BMesh:
        """A tube through the points with a radius at each and `steps` rings for each span, closed by a cap at each end or by a point where the radius is 0, its rings turned along the path without twisting."""
        part = bmesh.new()
        path, radii = BlenderModel.smooth(points, radii, steps)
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
    def smooth(points: list[tuple[float, float, float]], radii: list[float], steps: int = 4) -> tuple[list[Vector], list[float]]:
        """The points of a Catmull-Rom curve through the points, `steps` for each span, with the radii between them, so a bent tube shows no corners."""
        given = [Vector(point) for point in points]
        path, between = [given[0]], [radii[0]]
        for place in range(len(given) - 1):
            before, start, end, after = given[max(place - 1, 0)], given[place], given[place + 1], given[min(place + 2, len(given) - 1)]
            for step in range(1, steps + 1):
                share = step / steps
                path.append(0.5 * (2 * start + (end - before) * share + (2 * before - 5 * start + 4 * end - after) * share**2 + (3 * start - before - 3 * end + after) * share**3))
                between.append(radii[place] + (radii[place + 1] - radii[place]) * share)
        return path, between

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
