import itertools
import math
from collections.abc import Callable
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

from haylen_art.blender_model import BlenderModel
from haylen_art.srgb import Srgb


class ToyMesh:
    """A painted model of the island in Blender, joined from closed parts, in meters with `z` up and its front toward `-y`.

    The colors of the vertices paint it, and two sets of texture coordinates tell the shaders how each vertex moves: how far it swings along the front, the share of a step at which it does, how far it lifts and how far it goes to the side.
    """

    # The angle past which an edge of a part with corners stays sharp.
    SHARP_ANGLE = math.radians(48)

    # What a part that never moves carries.
    STILL = (0.0, 0.0, 0.0, 0.0)

    def __init__(self) -> None:
        self.parts = []

    def add(self, part: bmesh.types.BMesh, paint: Callable | tuple, motion: Callable | None = None) -> None:
        """Adds a part with its paint, a color of sRGB or a function that gives one for a point and its normal, and with the function that tells how a point moves."""
        bmesh.ops.recalc_face_normals(part, faces=part.faces)
        for edge in part.edges:
            edge.smooth = edge.calc_face_angle(0) < ToyMesh.SHARP_ANGLE
        self.add_round(part, paint, motion)

    def add_round(self, part: bmesh.types.BMesh, paint: Callable | tuple, motion: Callable | None = None) -> None:
        """Adds a part that is round all over, such as a ball, a tube or a grown skin, which shades smooth however few triangles it has."""
        self.parts.append((part, paint if callable(paint) else lambda point, normal: paint, motion or (lambda point: ToyMesh.STILL)))

    @staticmethod
    def blend(first: tuple, second: tuple, share: float) -> tuple:
        share = min(max(share, 0.0), 1.0)
        return tuple(a + (b - a) * share for a, b in zip(first, second, strict=True))

    @staticmethod
    def two_tone(light: tuple, dark: tuple, low: float, high: float) -> Callable:
        """The paint of the family style: the light tone on what faces the sky and stands high, the dark one below, with a short blend between them."""

        def paint(point: Vector, normal: Vector) -> tuple:
            height = (point.z - low) / max(high - low, 1e-6)
            return ToyMesh.blend(dark, light, (normal.z * 0.5 + height * 0.9 - 0.12) * 2.2)

        return paint

    @staticmethod
    def grown(parts: list, voxel: float, faces: int, smooth: int = 6) -> bmesh.types.BMesh:
        """One closed skin around parts that overlap, smoothed where they meet and reduced to a count of triangles, as a crown of leaves or a fleece."""
        joined = bmesh.new()
        for part in parts:
            scratch = bpy.data.meshes.new("part")
            part.to_mesh(scratch)
            part.free()
            joined.from_mesh(scratch)
            bpy.data.meshes.remove(scratch)
        mesh = bpy.data.meshes.new("grown")
        joined.to_mesh(mesh)
        joined.free()
        model = bpy.data.objects.new("grown", mesh)
        bpy.context.scene.collection.objects.link(model)
        remesh = model.modifiers.new("remesh", "REMESH")
        remesh.mode, remesh.voxel_size = "VOXEL", voxel
        smoothing = model.modifiers.new("smooth", "SMOOTH")
        smoothing.factor, smoothing.iterations = 0.5, smooth
        evaluated = model.evaluated_get(bpy.context.evaluated_depsgraph_get())
        count = sum(len(polygon.vertices) - 2 for polygon in evaluated.to_mesh().polygons)
        evaluated.to_mesh_clear()
        decimate = model.modifiers.new("decimate", "DECIMATE")
        decimate.ratio = min(1.0, faces / count)
        evaluated = model.evaluated_get(bpy.context.evaluated_depsgraph_get())
        result = bmesh.new()
        result.from_mesh(evaluated.to_mesh())
        evaluated.to_mesh_clear()
        bpy.data.objects.remove(model)
        bpy.data.meshes.remove(mesh)
        return result

    @staticmethod
    def ball(center: tuple, radii: tuple | float, segments: int = 12, rings: int = 8, turn: Matrix | None = None) -> bmesh.types.BMesh:
        """An ellipsoid around a point, turned by the matrix."""
        size = radii if isinstance(radii, tuple) else (radii, radii, radii)
        return BlenderModel.ball(1.0, Matrix.Translation(center) @ (turn or Matrix.Identity(4)) @ Matrix.Diagonal((*size, 1)), segments, rings)

    @staticmethod
    def block(size: tuple, bevel: float, transform: Matrix) -> bmesh.types.BMesh:
        """A box whose edges are cut by one flat bevel, or stay sharp for a bevel of 0, as the many small boards do."""
        part = bmesh.new()
        bmesh.ops.create_cube(part, size=1.0)
        bmesh.ops.scale(part, vec=Vector(size), verts=part.verts)
        if bevel > 0:
            bmesh.ops.bevel(part, geom=list(part.edges), offset=bevel, segments=1, affect="EDGES", profile=0.5)
        bmesh.ops.transform(part, matrix=transform, verts=part.verts)
        return part

    @staticmethod
    def leaf(points: list, widths: list, thickness: float, fold: float = 0.0) -> bmesh.types.BMesh:
        """A thin closed blade along the points with a width at each but the last, where it ends in a point. It is thickest along its middle and folds up along it by a share of its width."""
        part = bmesh.new()
        rings = []
        path = [Vector(point) for point in points]
        for place, half in enumerate(width / 2 for width in widths):
            center = path[place]
            ahead = (path[place + 1] - path[max(place - 1, 0)]).normalized()
            across = ahead.cross(Vector((0, 0, 1)))
            across = across.normalized() if across.length > 1e-6 else Vector((1, 0, 0))
            up = across.cross(ahead).normalized()
            corners = [across * -half + up * half * fold, up * thickness / 2, across * half + up * half * fold, up * -thickness / 2]
            rings.append([part.verts.new(center + corner) for corner in corners])
        for lower, upper in itertools.pairwise(rings):
            for step in range(4):
                following = (step + 1) % 4
                part.faces.new((lower[step], lower[following], upper[following], upper[step]))
        tip = part.verts.new(path[-1])
        for step in range(4):
            part.faces.new((rings[-1][step], rings[-1][(step + 1) % 4], tip))
        part.faces.new(list(reversed(rings[0])))
        return part

    def build(self, name: str) -> bpy.types.Object:
        """Joins the parts into one mesh with their paint and their motion."""
        joined = bmesh.new()
        colors = joined.verts.layers.float_color.new("Color")
        swing, lift = joined.verts.layers.float_vector.new("swing"), joined.verts.layers.float_vector.new("lift")
        for part, paint, motion in self.parts:
            bmesh.ops.recalc_face_normals(part, faces=part.faces)
            part.normal_update()
            placed = {}
            for vertex in part.verts:
                copy = joined.verts.new(vertex.co)
                copy[colors] = (*Srgb.linear_color(paint(vertex.co, vertex.normal))[:3], 1.0)
                moves = motion(vertex.co)
                copy[swing], copy[lift] = Vector((moves[0], moves[1], 0)), Vector((moves[2], moves[3], 0))
                placed[vertex] = copy
            for face in part.faces:
                joined.faces.new([placed[vertex] for vertex in face.verts])
            for edge in part.edges:
                joined.edges.get([placed[vertex] for vertex in edge.verts]).smooth = edge.smooth
            part.free()
        bmesh.ops.triangulate(joined, faces=joined.faces)
        self.lay_motion(joined, swing, lift)
        mesh = bpy.data.meshes.new(name)
        joined.to_mesh(mesh)
        joined.free()
        for polygon in mesh.polygons:
            polygon.use_smooth = True
        mesh.color_attributes.active_color_index = mesh.color_attributes.render_color_index = 0
        mesh.materials.append(BlenderModel.material("paint"))
        model = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(model)
        return model

    @staticmethod
    def lay_motion(joined: bmesh.types.BMesh, swing: object, lift: object) -> None:
        """Copies the motion into two sets of texture coordinates, whose second number the exporter turns upside down."""
        first, second = joined.loops.layers.uv.new("Swing"), joined.loops.layers.uv.new("Lift")
        for face in joined.faces:
            for loop in face.loops:
                loop[first].uv = (loop.vert[swing].x, 1 - loop.vert[swing].y)
                loop[second].uv = (loop.vert[lift].x, 1 - loop.vert[lift].y)

    @staticmethod
    def write(folder: Path, name: str, build: Callable) -> None:
        """Writes the model that the function builds in an empty scene as a GLB file and tells its triangles."""
        bpy.ops.wm.read_factory_settings(use_empty=True)
        model = build().build(name)
        bpy.ops.export_scene.gltf(
            filepath=str(folder / f"{name}.glb"),
            export_format="GLB",
            export_yup=True,
            export_apply=True,
            export_texcoords=True,
            export_normals=True,
            export_tangents=False,
            export_materials="EXPORT",
            export_vertex_color="ACTIVE",
            export_all_vertex_colors=False,
            export_attributes=False,
            export_cameras=False,
            export_lights=False,
            export_animations=False,
            export_extras=False,
        )
        print(f"Wrote `{name}.glb` with {len(model.data.polygons)} triangles.")
