import math

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape
from haylen_art.vector_math import VectorMath


class LowPoly:
    """The shapes of the models of the game, each with as few triangles as its outline needs. Their bevels lie in their normals, which lean toward the edges, so the light rounds a corner that costs nothing."""

    # How far the normal of a corner leans out of its face.
    LEAN = 0.42

    # A corner counts as hidden once it lies this far inside another mass, since the flat faces of a mass lie a little under its round shape.
    SUNK = -0.06

    @staticmethod
    def box(size: tuple, bottom: bool = False) -> dict:
        """Returns a box around its middle, whose faces shade toward their edges, without the face below unless it is seen."""
        mesh = MeshShape.empty()
        for normal, tangent in (((1, 0, 0), (0, 0, -1)), ((-1, 0, 0), (0, 0, 1)), ((0, 1, 0), (1, 0, 0)), ((0, 0, 1), (1, 0, 0)), ((0, 0, -1), (-1, 0, 0)), ((0, -1, 0), (1, 0, 0)))[
            : 6 if bottom else 5
        ]:
            across = VectorMath.cross(normal, tangent)
            first = len(mesh["positions"])
            for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                mesh["positions"].append(tuple((normal[axis] + u * tangent[axis] + v * across[axis]) * size[axis] / 2 for axis in range(3)))
                mesh["normals"].append(VectorMath.normalize(tuple(normal[axis] + LowPoly.LEAN * (u * tangent[axis] + v * across[axis]) for axis in range(3))))
                mesh["uvs"].append((0.0, 0.0))
            mesh["indices"].extend((first, first + 1, first + 2, first, first + 2, first + 3))
        return mesh

    @staticmethod
    def block(mesh: ColorMesh, size: tuple, middle: tuple, color: tuple, yaw: float = 0.0, bottom: bool = False, part: str = "paint") -> None:
        mesh.add(MeshShape.place(LowPoly.box(size, bottom), middle, yaw=yaw), ColorMesh.plain(color), part=part)

    @staticmethod
    def lump(mesh: ColorMesh, center: tuple, radii: tuple, paint, rings: int = 4, segments: int = 7) -> None:
        """Adds a round mass, such as a part of a crown, a cloud or a stone."""
        mesh.ellipsoid(center, radii, paint, rings=rings, segments=segments)

    @staticmethod
    def clump(mesh: ColorMesh, masses: tuple, paint, shade: tuple, part: str = "paint", floor: float = -math.inf) -> None:
        """Adds round masses that grow into each other, each a center, its radii and how fine it is. What lies inside another mass or under the floor is left out, so every triangle counts for the outline, and the colors run toward `shade` in the folds between the masses."""
        lists = mesh.lists(part)
        for index, (center, radii, fine) in enumerate(masses):
            others = [(middle, size) for other, (middle, size, _) in enumerate(masses) if other != index]
            corners, faces = LowPoly.ball(fine)
            places = [tuple(center[axis] + corner[axis] * radii[axis] for axis in range(3)) for corner in corners]
            hidden = [place[1] < floor or any(LowPoly.outside(place, *other) < LowPoly.SUNK for other in others) for place in places]
            shown = [face for face in faces if not all(hidden[corner] for corner in face)]
            kept = {corner: len(lists["positions"]) + order for order, corner in enumerate(sorted({corner for face in shown for corner in face}))}
            for corner in kept:
                fold = min((ColorMesh.smooth(-0.05, 0.40, LowPoly.outside(places[corner], *other)) for other in others), default=1.0)
                normal = VectorMath.normalize(tuple(corners[corner][axis] / radii[axis] for axis in range(3)))
                mesh.vertex(lists, places[corner], normal, lambda position, way, fold=fold: ColorMesh.blend(shade, paint(position, way), 0.72 + 0.28 * fold))
            for face in shown:
                LowPoly.face(lists, tuple(kept[corner] for corner in face))

    @staticmethod
    def outside(place: tuple, center: tuple, radii: tuple) -> float:
        """Returns how far a point lies outside a round mass, as a share of its size, which is negative inside it."""
        return math.sqrt(sum(((place[axis] - center[axis]) / radii[axis]) ** 2 for axis in range(3))) - 1.0

    @staticmethod
    def ball(fine: int) -> tuple:
        """Returns the corners and the triangles of a round ball, twenty equal faces around a tip that points up, each with its sides cut into `fine` parts."""
        level, reach = 1 / math.sqrt(5), 2 / math.sqrt(5)
        upper = [(reach * math.cos(math.tau * step / 5), level, reach * math.sin(math.tau * step / 5)) for step in range(5)]
        lower = [(reach * math.cos(math.tau * (step + 0.5) / 5), -level, reach * math.sin(math.tau * (step + 0.5) / 5)) for step in range(5)]
        base = [(0.0, 1.0, 0.0), *upper, *lower, (0.0, -1.0, 0.0)]
        sides = []
        for step in range(5):
            following = (step + 1) % 5
            sides += [(0, 1 + step, 1 + following), (1 + step, 6 + step, 1 + following), (1 + following, 6 + step, 6 + following), (11, 6 + step, 6 + following)]
        corners, faces, known = [], [], {}
        for a, b, c in sides:
            grid = {}
            for i in range(fine + 1):
                for j in range(fine + 1 - i):
                    point = VectorMath.normalize(tuple(base[a][axis] * (fine - i - j) + base[b][axis] * i + base[c][axis] * j for axis in range(3)))
                    key = tuple(round(value, 6) for value in point)
                    if key not in known:
                        known[key] = len(corners)
                        corners.append(point)
                    grid[i, j] = known[key]
            for i in range(fine):
                for j in range(fine - i):
                    faces.append((grid[i, j], grid[i + 1, j], grid[i, j + 1]))
                    if i + j < fine - 1:
                        faces.append((grid[i + 1, j], grid[i + 1, j + 1], grid[i, j + 1]))
        return corners, faces

    @staticmethod
    def post(mesh: ColorMesh, start: tuple, end: tuple, radii: tuple, color: tuple, sides: int = 5) -> None:
        """Adds a bar of a few sides that shades as a round one, open at both ends, which stand in the ground or under a head."""
        side, across = ColorMesh.frame(start, end)
        lists = mesh.lists("paint")
        first = len(lists["positions"])
        for point, radius in ((start, radii[0]), (end, radii[1])):
            for step in range(sides):
                turn = math.tau * step / sides
                out = tuple(side[axis] * math.cos(turn) + across[axis] * math.sin(turn) for axis in range(3))
                mesh.vertex(lists, tuple(point[axis] + out[axis] * radius for axis in range(3)), out, lambda _position, _normal: color)
        for step in range(sides):
            following = (step + 1) % sides
            LowPoly.face(lists, (first + step, first + following, first + sides + following))
            LowPoly.face(lists, (first + step, first + sides + following, first + sides + step))

    @staticmethod
    def fan(mesh: ColorMesh, center: tuple, rim: list, normal: tuple, color: tuple, part: str = "paint") -> None:
        """Adds a flat piece around a point, such as a flower, a dot or a star, which shows the side of its normal."""
        lists = mesh.lists(part)
        first = len(lists["positions"])
        for point in (center, *rim):
            mesh.vertex(lists, point, normal, lambda _position, _normal: color)
        for step in range(len(rim)):
            LowPoly.face(lists, (first, first + 1 + step, first + 1 + (step + 1) % len(rim)))

    @staticmethod
    def disc(mesh: ColorMesh, rim: list, normal: tuple, color: tuple, lean: float = 0.0, part: str = "paint") -> None:
        """Adds a flat round piece without a point in its middle, whose normals lean out by a share, so it shades as a shallow dome."""
        lists = mesh.lists(part)
        first = len(lists["positions"])
        middle = tuple(sum(point[axis] for point in rim) / len(rim) for axis in range(3))
        for point in rim:
            out = VectorMath.normalize(ColorMesh.subtract(point, middle))
            mesh.vertex(lists, point, VectorMath.normalize(tuple(normal[axis] + lean * out[axis] for axis in range(3))), lambda _position, _normal: color)
        for step in range(1, len(rim) - 1):
            LowPoly.face(lists, (first, first + step, first + step + 1))

    @staticmethod
    def face(lists: dict, corners: tuple) -> None:
        """Adds a triangle whose front looks the way that its normals do."""
        p0, p1, p2 = (lists["positions"][corner] for corner in corners)
        cross = VectorMath.cross(ColorMesh.subtract(p1, p0), ColorMesh.subtract(p2, p0))
        agrees = sum(VectorMath.dot(cross, lists["normals"][corner]) for corner in corners) > 0
        ColorMesh.triangle(lists, corners if agrees else (corners[0], corners[2], corners[1]))

    @staticmethod
    def circle(center: tuple, axes: tuple, radius: float, count: int) -> list:
        """Returns points around a center on the plane of two directions."""
        return [tuple(center[axis] + radius * (axes[0][axis] * math.cos(math.tau * step / count) + axes[1][axis] * math.sin(math.tau * step / count)) for axis in range(3)) for step in range(count)]

    @staticmethod
    def count(*meshes: ColorMesh) -> int:
        return sum(len(lists["indices"]) for mesh in meshes for lists in mesh.parts.values()) // 3
