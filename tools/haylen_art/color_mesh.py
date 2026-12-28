import itertools
import math
from typing import ClassVar

from haylen_art.gltf_builder import GltfBuilder
from haylen_art.srgb import Srgb
from haylen_art.vector_math import VectorMath


class ColorMesh:
    """Builds the painted meshes of the models of a sample: closed surfaces whose vertices carry their color, so a whole model draws with one material, besides the parts that glow, shine or change while the app runs."""

    # The materials that the parts of a model name. The colors of the vertices give each one its color.
    MATERIALS: ClassVar[dict[str, dict]] = {
        "paint": {"roughness": 0.85},
        "glow": {"roughness": 0.85, "emissive": "#FFB648", "strength": 4.0},
        "gloss": {"roughness": 0.30},
        "body": {"roughness": 0.30},
        "metal": {"roughness": 0.35, "metallic": 1.0},
        "glass": {"roughness": 0.08},
        "window": {"roughness": 0.12, "emissive": "#FFC878", "strength": 1.4},
        "neon": {"roughness": 0.40, "emissive": "#FF7AC0", "strength": 2.4},
        "relay": {"roughness": 0.40, "emissive": "#5BE7D8", "strength": 3.0},
        "streetlight": {"roughness": 0.50, "emissive": "#FFDCA0", "strength": 6.0},
        "red": {"roughness": 0.30},
        "amber": {"roughness": 0.30},
        "green": {"roughness": 0.30},
        "eye": {"roughness": 0.40, "emissive": "#FF3A2D", "strength": 1.6},
        "lamp": {"roughness": 0.30, "emissive": "#FFF0C8", "strength": 1.5},
        "tail": {"roughness": 0.30, "emissive": "#FF2A20", "strength": 0.8},
    }

    def __init__(self) -> None:
        self.parts = {}

    def lists(self, part: str) -> dict:
        """Returns the lists of a part of the model, which draws with the material of its name."""
        return self.parts.setdefault(part, {"positions": [], "normals": [], "colors": [], "joints": [], "weights": [], "indices": []})

    def influences(self, bones: list) -> tuple:
        """Returns the joints and the weights of a vertex, which a model without a skeleton leaves empty."""
        return (), ()

    @staticmethod
    def smooth(edge0: float, edge1: float, value: float) -> float:
        t = min(max((value - edge0) / (edge1 - edge0), 0.0), 1.0)
        return t * t * (3.0 - 2.0 * t)

    @staticmethod
    def subtract(a: tuple, b: tuple) -> tuple:
        return tuple(x - y for x, y in zip(a, b, strict=True))

    @staticmethod
    def grid_normal(grid: list, ring: int, segment: int) -> tuple | None:
        """Returns the normal of a point of a grid that closes around its segments, or nothing where its neighbors meet in one point."""
        above, below = grid[max(ring - 1, 0)][segment], grid[min(ring + 1, len(grid) - 1)][segment]
        count = len(grid[ring]) - 1
        before, after = grid[ring][(segment - 1) % count], grid[ring][(segment + 1) % count]
        cross = VectorMath.cross(ColorMesh.subtract(below, above), ColorMesh.subtract(after, before))
        return VectorMath.normalize(cross) if VectorMath.dot(cross, cross) > 1e-16 else None

    @staticmethod
    def pole_normal(normals: list, ring: int) -> tuple:
        """Returns the normal of a ring that is one point, the mean of the normals of the ring beside it."""
        near = normals[1 if ring == 0 else ring - 1]
        return VectorMath.normalize(tuple(sum(normal[axis] for normal in near if normal) for axis in range(3)))

    @staticmethod
    def volume(grid: list) -> float:
        """Returns the signed volume that a grid closes, whose sign tells which way its triangles run."""
        total = 0.0
        for ring in range(len(grid) - 1):
            for segment in range(len(grid[ring]) - 1):
                a, b, c, d = grid[ring][segment], grid[ring + 1][segment], grid[ring + 1][segment + 1], grid[ring][segment + 1]
                total += VectorMath.dot(a, VectorMath.cross(b, c)) + VectorMath.dot(a, VectorMath.cross(c, d))
        return total

    def surface(self, rings: int, segments: int, point, paint, bones=None, part: str = "paint", crisp: bool = False) -> None:
        """Adds a closed surface, a grid that `point(u, v)` places from one end at `u` of zero to the other at one, around by `v`. The function `paint(position, normal)` colors each vertex in sRGB, and `bones(position)` gives the bones that a rigged model follows. The `part` names the material of the surface. A `crisp` surface paints each cell of the grid in the one color of its middle, so its lines of color stay sharp on few cells."""
        grid = [[point(ring / rings, segment / segments) for segment in range(segments)] for ring in range(rings + 1)]
        for ring in grid:
            ring.append(ring[0])
        normals = [[ColorMesh.grid_normal(grid, ring, segment) for segment in range(segments + 1)] for ring in range(rings + 1)]
        side = 1.0 if ColorMesh.volume(grid) > 0 else -1.0
        for ring, row in enumerate(normals):
            if None in row:
                normals[ring] = [ColorMesh.pole_normal(normals, ring)] * (segments + 1)
        lists = self.lists(part)
        if crisp:
            self.cells(lists, grid, normals, side, paint, bones)
            return
        first = len(lists["positions"])
        for ring in range(rings + 1):
            for segment in range(segments + 1):
                normal = tuple(side * value for value in normals[ring][segment])
                self.vertex(lists, grid[ring][segment], normal, paint, bones)
        for ring in range(rings):
            for segment in range(segments):
                a = first + ring * (segments + 1) + segment
                b = a + segments + 1
                for triangle in ((a, b, b + 1), (a, b + 1, a + 1)):
                    ColorMesh.triangle(lists, triangle if side > 0 else (triangle[0], triangle[2], triangle[1]))

    def cells(self, lists: dict, grid: list, normals: list, side: float, paint, bones) -> None:
        """Adds the cells of a grid with vertices of their own, which keep the smooth normals of the grid and take the color of the middle of their cell."""
        for ring, segment in itertools.product(range(len(grid) - 1), range(len(grid[0]) - 1)):
            corners = ((ring, segment), (ring + 1, segment), (ring + 1, segment + 1), (ring, segment + 1))
            places = [grid[row][column] for row, column in corners]
            turned = [tuple(side * value for value in normals[row][column]) for row, column in corners]
            color = paint(*(tuple(sum(values) / 4 for values in zip(*points, strict=True)) for points in (places, turned)))
            first = len(lists["positions"])
            for position, normal in zip(places, turned, strict=True):
                self.vertex(lists, position, normal, lambda position, normal, color=color: color, bones)
            for triangle in ((0, 1, 2), (0, 2, 3)):
                ordered = triangle if side > 0 else (triangle[0], triangle[2], triangle[1])
                ColorMesh.triangle(lists, tuple(first + corner for corner in ordered))

    def vertex(self, lists: dict, position: tuple, normal: tuple, paint, bones=None) -> None:
        joints, weights = self.influences(bones(position) if bones else [])
        lists["positions"].append(position)
        lists["normals"].append(normal)
        lists["colors"].append(Srgb.linear_color(paint(position, normal)))
        lists["joints"].append(joints)
        lists["weights"].append(weights)

    @staticmethod
    def triangle(lists: dict, triangle: tuple) -> None:
        """Adds a triangle and drops one whose corners meet."""
        p0, p1, p2 = (lists["positions"][corner] for corner in triangle)
        cross = VectorMath.cross(ColorMesh.subtract(p1, p0), ColorMesh.subtract(p2, p0))
        if VectorMath.dot(cross, cross) > 1e-14:
            lists["indices"].extend(triangle)

    def add(self, mesh: dict, paint, offset: tuple = (0.0, 0.0, 0.0), bones=None, part: str = "paint") -> None:
        """Adds a mesh of `MeshShape`, moved by the offset."""
        lists = self.lists(part)
        first = len(lists["positions"])
        for position, normal in zip(mesh["positions"], mesh["normals"], strict=True):
            self.vertex(lists, tuple(value + move for value, move in zip(position, offset, strict=True)), normal, paint, bones)
        lists["indices"].extend(first + index for index in mesh["indices"])

    @staticmethod
    def ellipsoid_point(center: tuple, radii: tuple, u: float, v: float) -> tuple:
        polar, angle = math.pi * u, 2.0 * math.pi * v
        unit = (math.sin(polar) * math.sin(angle), math.cos(polar), math.sin(polar) * math.cos(angle))
        return tuple(center[axis] + unit[axis] * radii[axis] for axis in range(3))

    def ellipsoid(self, center: tuple, radii: tuple, paint, bones=None, rings: int = 12, segments: int = 18, part: str = "paint") -> None:
        self.surface(rings, segments, lambda u, v: ColorMesh.ellipsoid_point(center, radii, u, v), paint, bones, part)

    @staticmethod
    def frame(start: tuple, end: tuple) -> tuple:
        """Returns two directions across the line from `start` to `end`."""
        along = VectorMath.normalize(ColorMesh.subtract(end, start))
        helper = (0.0, 0.0, 1.0) if abs(along[2]) < 0.9 else (1.0, 0.0, 0.0)
        side = VectorMath.normalize(VectorMath.cross(helper, along))
        return side, VectorMath.cross(along, side)

    @staticmethod
    def limb_point(start: tuple, end: tuple, radii: tuple, frame: tuple, u: float, v: float) -> tuple:
        """Returns a point of a limb with round ends, whose first and last quarters of `u` turn around the ends."""
        length = math.dist(start, end)
        turn = (1.0 - min(u, 0.25) * 4.0 - max(u - 0.75, 0.0) * 4.0) * math.pi / 2
        share = min(max((u - 0.25) * 2.0, 0.0), 1.0)
        radius = radii[0] + (radii[1] - radii[0]) * share
        along = share * length
        if u < 0.25:
            along, radius = -radii[0] * math.sin(turn), radii[0] * math.cos(turn)
        elif u > 0.75:
            along, radius = length + radii[1] * math.sin(-turn), radii[1] * math.cos(turn)
        angle = 2.0 * math.pi * v
        return tuple(start[axis] + (end[axis] - start[axis]) * along / length + radius * (frame[0][axis] * math.cos(angle) + frame[1][axis] * math.sin(angle)) for axis in range(3))

    def limb(self, start: tuple, end: tuple, radii: tuple, paint, bones=None, rings: int = 16, segments: int = 14, part: str = "paint") -> None:
        """Adds a rounded limb from `start` to `end` whose radius goes from the first of `radii` to the second."""
        frame = ColorMesh.frame(start, end)
        self.surface(rings, segments, lambda u, v: ColorMesh.limb_point(start, end, radii, frame, u, v), paint, bones, part)

    @staticmethod
    def profile_point(profile: list, u: float, v: float) -> tuple:
        height, radius = profile[round(u * (len(profile) - 1))]
        angle = 2.0 * math.pi * v
        return (radius * math.sin(angle), height, radius * math.cos(angle))

    def revolve(self, profile: list, paint, bones=None, segments: int = 24, shape=None, part: str = "paint", crisp: bool = False) -> None:
        """Adds a profile, pairs of a height and a radius, turned around `y`, whose points the function `shape` may move. The profile starts and ends on the axis, so the surface closes."""
        place = shape or (lambda position: position)
        self.surface(len(profile) - 1, segments, lambda u, v: place(ColorMesh.profile_point(profile, u, v)), paint, bones, part, crisp)

    def tube(self, points: list, radii: list, paint, segments: int = 10) -> None:
        """Adds a bent tube through the points with the radius of each, closed at both ends."""
        frame = ColorMesh.frame(points[0], points[-1])
        path = [points[0], *points, points[-1]]
        widths = [0.0, *radii, 0.0]
        self.surface(len(path) - 1, segments, lambda u, v: ColorMesh.tube_point(path, widths, frame, u, v), paint)

    @staticmethod
    def tube_point(path: list, widths: list, frame: tuple, u: float, v: float) -> tuple:
        index = round(u * (len(path) - 1))
        angle = 2.0 * math.pi * v
        return tuple(path[index][axis] + widths[index] * (frame[0][axis] * math.cos(angle) + frame[1][axis] * math.sin(angle)) for axis in range(3))

    @staticmethod
    def plain(color: tuple):
        """Returns a paint of one color."""
        return lambda position, normal: color

    @staticmethod
    def two_tone(light: tuple, dark: tuple, edge: float = 0.0):
        """Returns the paint of the family style of the samples: the light color on what faces the sky and the dark one below, with a short blend."""
        return lambda position, normal: ColorMesh.blend(dark, light, ColorMesh.smooth(edge - 0.25, edge + 0.25, normal[1]))

    @staticmethod
    def blend(first: tuple, second: tuple, share: float) -> tuple:
        return tuple(a + (b - a) * share for a, b in zip(first, second, strict=True))

    @staticmethod
    def material(builder: GltfBuilder, name: str) -> int:
        """Returns the place in the file of the material of a part, which the meshes of the file share."""
        for index, known in enumerate(builder.document.get("materials", [])):
            if known["name"] == name:
                return index
        look = ColorMesh.MATERIALS[name]
        material = {"name": name, "pbrMetallicRoughness": {"metallicFactor": look.get("metallic", 0.0), "roughnessFactor": look["roughness"]}}
        if "emissive" in look:
            material["emissiveFactor"] = Srgb.linear_factors(look["emissive"])
            material["extensions"] = {"KHR_materials_emissive_strength": {"emissiveStrength": look["strength"]}}
            builder.document["extensionsUsed"] = ["KHR_materials_emissive_strength"]
        return builder.add("materials", material)

    def primitives(self, builder: GltfBuilder) -> list:
        """Adds the accessors and the materials of the parts and returns the primitives of the mesh."""
        result = []
        for name, lists in self.parts.items():
            attributes = {
                "POSITION": builder.accessor(lists["positions"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
                "NORMAL": builder.accessor(lists["normals"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "COLOR_0": builder.accessor(lists["colors"], "float", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
            }
            if lists["joints"][0]:
                attributes["JOINTS_0"] = builder.accessor(lists["joints"], "unsignedByte", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False)
                attributes["WEIGHTS_0"] = builder.accessor(lists["weights"], "float", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False)
            kind = "unsignedShort" if len(lists["positions"]) < 65536 else "unsignedInt"
            indices = builder.accessor(lists["indices"], kind, "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER)
            result.append({"attributes": attributes, "indices": indices, "material": ColorMesh.material(builder, name)})
        return result

    def glb(self, name: str, children: tuple = ()) -> bytes:
        """Returns the file of a model without a skeleton: a node with this mesh, and under it a node for each of the `children`, tuples of a name, a place and a `ColorMesh`, such as the wheels of a car, where equal meshes share one."""
        builder = GltfBuilder()
        root = builder.add("nodes", {"name": name, "mesh": builder.add("meshes", {"name": name, "primitives": self.primitives(builder)})})
        shared = {}
        for child, place, mesh in children:
            if id(mesh) not in shared:
                shared[id(mesh)] = builder.add("meshes", {"name": child, "primitives": mesh.primitives(builder)})
            node = builder.add("nodes", {"name": child, "translation": list(place), "mesh": shared[id(mesh)]})
            builder.document["nodes"][root].setdefault("children", []).append(node)
        builder.add("scenes", {"nodes": [root]})
        builder.document["scene"] = 0
        return builder.glb()
