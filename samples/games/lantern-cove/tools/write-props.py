"""Writes the props of the island, one file for each, into `content/models/`: the oil barrel, the crate, the rowing boat, the dock, the beacon, the cottage of the camp, the pole with the lantern, the palm, the bush, the rocks and a tuft of grass.

Every prop is made for the game in one style: rounded shapes at their real size in meters, light from above painted into the colors of the vertices and one accent color on what the person can use. Run it from the repository with `uv run samples/games/lantern-cove/tools/write-props.py`. The same run always writes the same files.
"""

import itertools
import math
import random
from collections.abc import Callable
from pathlib import Path

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape
from haylen_art.vector_math import VectorMath


class PropModels:
    """Builds and writes the props of the island."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models"

    # The colors in sRGB, from the palette of the style guide of the game.
    WOOD = (0.76, 0.53, 0.33)
    WOOD_DARK = (0.55, 0.35, 0.22)
    WOOD_LIGHT = (0.87, 0.67, 0.44)
    IRON = (0.25, 0.27, 0.40)
    ACCENT = (1.0, 0.76, 0.22)
    CREAM = (0.99, 0.92, 0.77)
    RED = (0.90, 0.30, 0.25)
    STONE = (0.72, 0.73, 0.78)
    STONE_DARK = (0.48, 0.49, 0.58)
    GRASS = (0.48, 0.78, 0.30)
    LEAF = (0.34, 0.65, 0.29)
    LEAF_DARK = (0.17, 0.44, 0.27)
    TRUNK = (0.68, 0.50, 0.34)
    GLOW = (1.0, 0.85, 0.50)

    @staticmethod
    def barrel() -> ColorMesh:
        """The barrel of oil, 0.8 meters tall around its middle, with iron hoops and a yellow band that marks what the person carries."""
        mesh = ColorMesh()
        profile = [(-0.37, 0.0), (-0.40, 0.27), (-0.27, 0.305), (-0.10, 0.335), (0.10, 0.335), (0.27, 0.305), (0.40, 0.27), (0.37, 0.0)]
        mesh.revolve(profile, PropModels.barrel_color, segments=12, crisp=True)
        for height, radius in ((-0.29, 0.303), (-0.15, 0.330), (0.15, 0.330), (0.29, 0.303)):
            mesh.surface(1, 12, PropModels.ring([(height - 0.025, radius + 0.008), (height + 0.025, radius + 0.008)]), ColorMesh.plain(PropModels.IRON))
        mesh.add(MeshShape.box((0.08, 0.04, 0.08), without=((0, -1, 0),)), ColorMesh.plain(PropModels.IRON), (0.12, 0.39, 0.0))
        return mesh

    @staticmethod
    def ring(profile: list) -> Callable:
        """Returns the points of a profile turned around `y`, without closing its ends."""
        return lambda u, v: ColorMesh.profile_point(profile, u, v)

    @staticmethod
    def barrel_color(position: tuple, normal: tuple) -> tuple:
        if abs(position[1]) < 0.10:
            return PropModels.ACCENT
        if abs(position[1]) > 0.38:
            return PropModels.WOOD_LIGHT
        stave = math.floor(math.atan2(position[0], position[2]) / (math.pi / 6))
        return ColorMesh.blend(PropModels.WOOD, PropModels.WOOD_DARK, 0.45 * (stave % 2))

    @staticmethod
    def crate() -> ColorMesh:
        """A crate of 0.7 meters with a frame of light wood, for the person to push and climb."""
        mesh = ColorMesh()
        for board in range(4):
            tone = ColorMesh.blend(PropModels.WOOD, PropModels.WOOD_DARK, 0.35 * (board % 2))
            mesh.add(MeshShape.box((0.64, 0.16, 0.64), without=((0, -1, 0),) if board else ()), ColorMesh.plain(tone), (0.0, -0.24 + 0.16 * board, 0.0))
        for a in (-0.31, 0.31):
            for b in (-0.31, 0.31):
                mesh.add(MeshShape.box((0.70, 0.10, 0.10)), ColorMesh.plain(PropModels.WOOD_LIGHT), (0.0, a * 0.97, b * 0.97))
                mesh.add(MeshShape.box((0.10, 0.51, 0.10)), ColorMesh.plain(PropModels.WOOD_LIGHT), (a * 0.97, 0.0, b * 0.97))
                mesh.add(MeshShape.box((0.10, 0.10, 0.51)), ColorMesh.plain(PropModels.WOOD_LIGHT), (a * 0.97, b * 0.97, 0.0))
        return mesh

    @staticmethod
    def hull_width(z: float) -> float:
        """Returns half the width of the boat at a place along it, whose bow lies at negative `z`."""
        share = min(max((z + 1.95) / 3.75, 0.0), 1.0)
        return 0.05 + 0.75 * math.sin(math.pi * min(share * 0.64, 0.5)) ** 0.8 - 0.10 * max(share - 0.75, 0.0)

    @staticmethod
    def hull_line(across: float, inset: float, floor: float, z: float) -> tuple:
        """Returns a point of the hull at a place across it, from -1 at the left rim to 1 at the right one, moved in from the outside by the inset and up from the keel by the floor."""
        half = PropModels.hull_width(z) - inset
        rim = 0.42 + 0.26 * max((-z - 0.6) / 1.35, 0.0) ** 2
        keel = -0.32 + 0.30 * max((-z - 0.9) / 1.05, 0.0) ** 2 + floor + inset
        level = abs(across) ** 3.2
        return (across * max(half, 0.004) * (0.80 + 0.20 * level), keel + (rim - keel) * level, z)

    @staticmethod
    def add_planking(mesh: ColorMesh, sides: tuple, insets: tuple, floor: float, color: tuple, half: int = 6) -> None:
        """Adds a part of the shell of the boat between two places across it: a closed board as thick as the two insets are apart, from the stern to the bow, with `half` points across each of its faces."""
        first, last = sides
        places = [(first + (last - first) * step / (half - 1), insets[0]) for step in range(half)]
        places += [(last - (last - first) * step / (half - 1), insets[1]) for step in range(half)]
        mesh.surface(12, 2 * half, lambda u, v: PropModels.hull_line(*places[round(v * 2 * half) % (2 * half)], floor, 1.78 - 3.72 * u), ColorMesh.plain(color))

    @staticmethod
    def boat() -> ColorMesh:
        """The rowing boat, 3.8 meters long with its bow toward negative `z`, a bench at the stern for the person and a floor for the barrels."""
        mesh = ColorMesh()
        PropModels.add_planking(mesh, (-0.90, 0.90), (0.0, 0.03), 0.0, PropModels.CREAM, 8)
        PropModels.add_planking(mesh, (-0.97, 0.97), (0.03, 0.06), 0.28, PropModels.WOOD_LIGHT)
        for side in (-1.0, 1.0):
            PropModels.add_planking(mesh, (side * 0.90, side), (-0.012, 0.045), 0.0, PropModels.RED, 2)
            rim = [PropModels.hull_line(side, 0.02, 0.0, 1.78 - 3.68 * step / 9) for step in range(10)]
            mesh.tube(rim, [0.036] * len(rim), ColorMesh.plain(PropModels.WOOD_DARK), 4)
        mesh.limb((0.0, -0.02, -1.90), (0.0, 0.80, -1.99), (0.075, 0.065), ColorMesh.plain(PropModels.WOOD_DARK), rings=4, segments=6)
        width = PropModels.hull_width(1.76) * 2
        mesh.add(MeshShape.box((width - 0.02, 0.78, 0.08)), ColorMesh.plain(PropModels.RED), (0.0, 0.05, 1.76))
        mesh.add(MeshShape.box((1.30, 0.06, 0.34)), ColorMesh.plain(PropModels.WOOD), (0.0, 0.24, 1.28))
        mesh.add(MeshShape.box((2 * PropModels.hull_width(-0.98) - 0.16, 0.06, 0.24)), ColorMesh.plain(PropModels.WOOD), (0.0, 0.34, -0.98))
        mesh.add(MeshShape.box((0.05, 0.62, 0.26)), ColorMesh.plain(PropModels.WOOD_DARK), (0.0, -0.08, 1.92))
        mesh.tube([(0.0, 0.46, 1.90), (0.0, 0.52, 1.52)], [0.03, 0.026], ColorMesh.plain(PropModels.WOOD_DARK), 4)
        mesh.tube([(0.0, 0.76, -1.95), (0.0, 0.98, -1.95)], [0.028, 0.022], ColorMesh.plain(PropModels.IRON), 4)
        mesh.ellipsoid((0.0, 1.06, -1.95), (0.085, 0.10, 0.085), ColorMesh.plain(PropModels.GLOW), rings=5, segments=8, part="glow")
        mesh.revolve([(1.13, 0.0), (1.14, 0.115), (1.22, 0.03), (1.23, 0.0)], ColorMesh.plain(PropModels.IRON), segments=8, shape=lambda point: (point[0], point[1], point[2] - 1.95))
        return mesh

    @staticmethod
    def dock() -> ColorMesh:
        """The dock, 2.4 meters wide and 8 long along `z` with its boards at `y` 0, on posts that reach down into the sand."""
        mesh = ColorMesh()
        for board in range(18):
            tone = PropModels.WOOD if board % 2 else PropModels.WOOD_LIGHT
            mesh.add(MeshShape.box((2.4 - 0.05 * (board % 3), 0.10, 0.415), without=((0, -1, 0),)), ColorMesh.plain(tone), (0.0, -0.05, -3.78 + board * 0.4447))
        for side in (-1.0, 1.0):
            mesh.add(MeshShape.box((0.14, 0.16, 7.9)), ColorMesh.plain(PropModels.WOOD_DARK), (side * 0.85, -0.18, 0.0))
            for place in (-3.6, -1.2, 1.2, 3.6):
                mesh.add(MeshShape.cylinder(0.11, 4.2, 6), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.18, -3.7, place))
                mesh.add(MeshShape.cylinder(0.125, 0.07, 6, 0.09), ColorMesh.plain(PropModels.CREAM), (side * 1.18, 0.5, place))
        return mesh

    @staticmethod
    def stones(position: tuple, normal: tuple) -> tuple:
        """The paint of a round wall of stones: rows with a darker joint, each stone in its own tone."""
        row = math.floor(position[1] / 0.42)
        turn = math.atan2(position[0], position[2]) / (2 * math.pi) * 8 + 0.5 * (row % 2)
        if position[1] / 0.42 - row < 0.10:
            return PropModels.STONE_DARK
        tone = (math.sin(row * 12.9 + math.floor(turn) * 78.2) * 43758.5) % 1.0
        return ColorMesh.blend(PropModels.STONE, PropModels.STONE_DARK, 0.45 * tone)

    @staticmethod
    def beacon() -> ColorMesh:
        """The beacon, a round tower of stone 3.4 meters tall with an iron bowl on top and a yellow ring at the height where the person pours the oil."""
        mesh = ColorMesh()
        tower = [(-1.0, 1.32), (0.0, 1.30)]
        for row in range(6):
            tower += [(0.42 * row + share, 1.30 - 0.148 * (0.42 * row + share)) for share in (0.045, 0.42)]
        mesh.surface(len(tower) - 1, 16, PropModels.ring(tower), PropModels.stones, crisp=True)
        mesh.revolve([(2.52, 0.92), (2.60, 1.10), (2.78, 1.10), (2.80, 0.0)], ColorMesh.plain(PropModels.STONE), segments=16)
        mesh.surface(3, 16, PropModels.ring([(1.02, 1.12), (1.03, 1.20), (1.13, 1.18), (1.14, 1.10)]), ColorMesh.plain(PropModels.ACCENT))
        bowl = [(2.78, 0.20), (2.95, 0.55), (3.38, 0.88), (3.36, 0.80), (3.12, 0.0)]
        mesh.revolve(bowl, ColorMesh.plain(PropModels.IRON), segments=14)
        for turn in range(5):
            angle = turn * 2.4
            start = (math.cos(angle) * 0.42, 3.16, math.sin(angle) * 0.42)
            end = (math.cos(angle + 2.6) * 0.30, 3.52, math.sin(angle + 2.6) * 0.30)
            mesh.tube([start, end], [0.085, 0.07], ColorMesh.plain(PropModels.WOOD_DARK), 5)
        return mesh

    @staticmethod
    def cottage() -> ColorMesh:
        """The cottage of the camp, 3.6 by 3 meters with a red roof, a door toward `z` and two windows that glow."""
        mesh, back = ColorMesh(), ((0, 0, -1),)
        mesh.add(MeshShape.beveled_box((3.9, 0.7, 3.3), 0.08), ColorMesh.plain(PropModels.STONE_DARK), (0.0, -0.10, 0.0))
        mesh.add(MeshShape.beveled_box((3.6, 2.2, 3.0), 0.06), ColorMesh.plain(PropModels.CREAM), (0.0, 1.30, 0.0))
        for side in (-1.0, 1.0):
            for depth in (-1.48, 1.48):
                mesh.add(MeshShape.box((0.18, 2.22, 0.18)), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.76, 1.30, depth))
        mesh.add(MeshShape.place(MeshShape.prism(3.5, 1.15, 2.96)), ColorMesh.plain(PropModels.CREAM), (0.0, 2.38, 0.0))
        for row in range(6):
            for side in (-1.0, 1.0):
                share = (row + 0.5) / 6
                tone = ColorMesh.blend(PropModels.RED, (0.70, 0.20, 0.22), 0.55 * (row % 2))
                board = PropModels.tilted(MeshShape.box((4.3, 0.12, 0.42)), side * 0.66)
                mesh.add(board, ColorMesh.plain(tone), (0.0, 2.30 + 1.33 * (1 - share) + 0.03, side * 1.84 * share))
        mesh.add(MeshShape.box((4.34, 0.16, 0.26)), ColorMesh.plain(PropModels.WOOD_DARK), (0.0, 3.66, 0.0))
        mesh.add(MeshShape.box((0.96, 1.70, 0.12), without=back), ColorMesh.plain(PropModels.WOOD_DARK), (0.0, 1.05, 1.50))
        for board in range(4):
            tone = ColorMesh.blend(PropModels.WOOD, PropModels.WOOD_DARK, 0.35 * (board % 2))
            mesh.add(MeshShape.box((0.20, 1.56, 0.12), without=back), ColorMesh.plain(tone), (-0.30 + 0.20 * board, 1.02, 1.54))
        mesh.add(MeshShape.box((0.07, 0.07, 0.06), without=back), ColorMesh.plain(PropModels.ACCENT), (0.28, 1.0, 1.62))
        for side in (-1.0, 1.0):
            mesh.add(MeshShape.box((0.74, 0.74, 0.10), without=back), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.12, 1.45, 1.50))
            mesh.add(MeshShape.box((0.58, 0.58, 0.10), without=back), ColorMesh.plain(PropModels.GLOW), (side * 1.12, 1.45, 1.525), part="glow")
            mesh.add(MeshShape.box((0.05, 0.58, 0.05), without=back), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.12, 1.45, 1.57))
            mesh.add(MeshShape.box((0.58, 0.05, 0.05), without=back), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.12, 1.45, 1.57))
        return mesh

    @staticmethod
    def tilted(mesh: dict, angle: float) -> dict:
        """Returns a mesh turned around the `x` axis."""
        cosine, sine = math.cos(angle), math.sin(angle)
        result = dict(mesh)
        for key in ("positions", "normals"):
            result[key] = [(x, y * cosine - z * sine, y * sine + z * cosine) for x, y, z in mesh[key]]
        return result

    @staticmethod
    def pole() -> ColorMesh:
        """The pole of the lamplighter, 1.3 meters long, held at the origin, with a lantern that hangs from its hook toward `z`."""
        mesh = ColorMesh()
        mesh.tube([(0.0, -0.45, 0.0), (0.0, 0.78, 0.0)], [0.024, 0.021], ColorMesh.plain(PropModels.WOOD_DARK), 6)
        mesh.tube([(0.0, 0.76, 0.0), (0.0, 0.86, 0.02), (0.0, 0.90, 0.09), (0.0, 0.87, 0.17), (0.0, 0.81, 0.19)], [0.018, 0.018, 0.016, 0.015, 0.013], ColorMesh.plain(PropModels.IRON), 5)
        mesh.revolve([(0.80, 0.0), (0.79, 0.03), (0.75, 0.085), (0.735, 0.088), (0.73, 0.0)], ColorMesh.plain(PropModels.IRON), segments=9, shape=PropModels.hung)
        mesh.revolve([(0.74, 0.0), (0.73, 0.062), (0.67, 0.074), (0.61, 0.062), (0.60, 0.0)], ColorMesh.plain(PropModels.GLOW), segments=9, shape=PropModels.hung, part="glow")
        mesh.revolve([(0.61, 0.0), (0.605, 0.075), (0.575, 0.072), (0.57, 0.0)], ColorMesh.plain(PropModels.IRON), segments=9, shape=PropModels.hung)
        return mesh

    @staticmethod
    def hung(point: tuple) -> tuple:
        return (point[0], point[1], point[2] + 0.19)

    @staticmethod
    def palm() -> ColorMesh:
        """A palm of 4.6 meters with a bent trunk, eight fronds that hang and three coconuts."""
        mesh = ColorMesh()
        path = [(0.9 * (step / 6) ** 1.7, -0.3 + 4.3 * step / 6, 0.0) for step in range(7)]
        mesh.tube(path, [0.23 - 0.10 * (step / 6) for step in range(7)], PropModels.trunk_color, 6)
        crown = path[-1]
        for leaf in range(8):
            angle = leaf * math.pi / 4 + 0.2 * (leaf % 2)
            PropModels.add_frond(mesh, crown, angle, 1.0 if leaf % 2 else 1.15, 0.55 if leaf % 2 else 0.30)
        for nut in range(3):
            angle = nut * 2.1 + 0.4
            mesh.ellipsoid((crown[0] + 0.17 * math.cos(angle), crown[1] - 0.14, 0.17 * math.sin(angle)), (0.115, 0.125, 0.115), ColorMesh.plain(PropModels.WOOD_DARK), rings=3, segments=5)
        return mesh

    @staticmethod
    def trunk_color(position: tuple, normal: tuple) -> tuple:
        return ColorMesh.blend(PropModels.TRUNK, PropModels.WOOD_DARK, ColorMesh.smooth(3.5, 0.0, position[1]))

    @staticmethod
    def add_frond(mesh: ColorMesh, crown: tuple, angle: float, size: float, rise: float) -> None:
        """Adds a frond: a thin closed leaf that rises from the crown, hangs at its end and folds along its middle."""
        mesh.surface(5, 4, lambda u, v: PropModels.frond_point(crown, angle, size, rise, u, v), PropModels.frond_color)

    @staticmethod
    def frond_point(crown: tuple, angle: float, size: float, rise: float, u: float, v: float) -> tuple:
        along = 2.05 * size * u
        height = rise * along - 0.52 * along * along / size
        half = 0.40 * size * math.sin(math.pi * min(u * 0.92 + 0.06, 1.0)) ** 0.7 if 0.0 < u < 1.0 else 0.0
        turn = 2 * math.pi * v
        side = half * math.cos(turn)
        lift = 0.018 * math.sin(turn) * (1.0 if half else 0.0) - 0.42 * abs(side)
        return (crown[0] + along * math.cos(angle) - side * math.sin(angle), crown[1] + height + lift, crown[2] + along * math.sin(angle) + side * math.cos(angle))

    @staticmethod
    def frond_color(position: tuple, normal: tuple) -> tuple:
        return ColorMesh.blend(PropModels.LEAF_DARK, PropModels.LEAF, ColorMesh.smooth(-0.3, 0.6, normal[1]))

    @staticmethod
    def bush() -> ColorMesh:
        """A bush of 0.9 meters, five round tufts of leaves with red berries."""
        mesh = ColorMesh()
        for x, y, z, radius in ((0.0, 0.42, 0.0, 0.46), (0.40, 0.28, 0.08, 0.34), (-0.38, 0.30, 0.10, 0.36), (0.08, 0.26, 0.40, 0.33), (-0.06, 0.28, -0.38, 0.35)):
            mesh.ellipsoid((x, y, z), (radius, radius * 0.9, radius), PropModels.bush_color, rings=5, segments=7)
        for turn in range(7):
            angle, height = turn * 2.4, 0.42 + 0.06 * (turn % 4)
            reach = 0.44 - 0.10 * (turn % 3)
            mesh.ellipsoid((reach * math.cos(angle), height + 0.24, reach * math.sin(angle)), (0.045, 0.045, 0.045), ColorMesh.plain(PropModels.RED), rings=2, segments=4)
        return mesh

    @staticmethod
    def bush_color(position: tuple, normal: tuple) -> tuple:
        return ColorMesh.blend(PropModels.LEAF_DARK, PropModels.LEAF, ColorMesh.smooth(-0.2, 0.7, normal[1]) * ColorMesh.smooth(0.0, 0.5, position[1]))

    @staticmethod
    def rock(seed: int, size: tuple) -> ColorMesh:
        """A rock cut by 18 flat planes, each a face of its own, gray with a cap of grass."""
        mesh = ColorMesh()
        randomness = random.Random(seed)
        planes = []
        for index in range(18):
            height = 1.0 - 2.0 * (index + 0.5) / 18
            angle = index * 2.39996
            reach = math.sqrt(1.0 - height * height)
            planes.append(((reach * math.cos(angle), height, reach * math.sin(angle)), randomness.uniform(0.72, 0.96)))
        corners = PropModels.cut_corners(planes)
        for normal, distance in planes:
            outline = PropModels.around(normal, [corner for corner in corners if abs(VectorMath.dot(corner, normal) - distance) < 1e-6])
            if len(outline) > 2:
                face = MeshShape.empty()
                MeshShape.polygon(face, [tuple(value * scale for value, scale in zip(corner, size, strict=True)) for corner in outline])
                mesh.add(face, PropModels.rock_color)
        return mesh

    @staticmethod
    def cut_corners(planes: list) -> list:
        """Returns the corners of the solid that lies behind all of the planes, each a normal with its distance: where three of them meet with no other in front."""
        corners = []
        for (first, a), (second, b), (third, c) in itertools.combinations(planes, 3):
            across = VectorMath.cross(second, third)
            volume = VectorMath.dot(first, across)
            if abs(volume) < 1e-6:
                continue
            parts = ((a, across), (b, VectorMath.cross(third, first)), (c, VectorMath.cross(first, second)))
            corner = tuple(sum(distance * way[axis] for distance, way in parts) / volume for axis in range(3))
            if all(VectorMath.dot(corner, normal) <= distance + 1e-6 for normal, distance in planes):
                corners.append(corner)
        return corners

    @staticmethod
    def around(normal: tuple, corners: list) -> list:
        """Returns the corners of a face in their order around its normal, counter-clockwise seen from outside."""
        if not corners:
            return []
        middle = tuple(sum(values) / len(corners) for values in zip(*corners, strict=True))
        side, up = ColorMesh.frame((0.0, 0.0, 0.0), normal)
        turn = 1.0 if VectorMath.dot(VectorMath.cross(side, up), normal) > 0 else -1.0
        spokes = [(ColorMesh.subtract(corner, middle), corner) for corner in corners]
        return [corner for _, corner in sorted((turn * math.atan2(VectorMath.dot(spoke, up), VectorMath.dot(spoke, side)), corner) for spoke, corner in spokes)]

    @staticmethod
    def rock_color(position: tuple, normal: tuple) -> tuple:
        stone = ColorMesh.blend(PropModels.STONE_DARK, PropModels.STONE, ColorMesh.smooth(-0.5, 0.7, normal[1]))
        return ColorMesh.blend(stone, PropModels.GRASS, ColorMesh.smooth(0.90, 0.96, normal[1]))

    @staticmethod
    def tuft() -> ColorMesh:
        """A tuft of six flat blades of grass up to 0.42 meters tall, dark at the root and light at the tip, which the wind bends and both of whose sides show. Their normals point up more than out, so the meadow takes the light as one soft surface."""
        mesh = ColorMesh()
        lists = mesh.lists("paint")
        for blade in range(6):
            angle, reach = blade * 2.4, 0.04 * math.sqrt(blade)
            out, side = (math.cos(angle), math.sin(angle)), (-math.sin(angle), math.cos(angle))
            tall, lean = 0.42 - 0.028 * blade, 0.10 + 0.016 * blade
            normal = VectorMath.normalize((out[0] * 0.5, 1.0, out[1] * 0.5))
            first = len(lists["positions"])
            for height, half in ((0.0, -0.026), (0.0, 0.026), (0.55, -0.019), (0.55, 0.019), (1.0, 0.0)):
                away = reach + lean * height * height
                position = (out[0] * away + side[0] * half, tall * height, out[1] * away + side[1] * half)
                mesh.vertex(lists, position, normal, PropModels.blade_color)
            for triangle in ((0, 1, 3), (0, 3, 2), (2, 3, 4)):
                ColorMesh.triangle(lists, tuple(first + corner for corner in triangle))
        return mesh

    @staticmethod
    def blade_color(position: tuple, normal: tuple) -> tuple:
        return ColorMesh.blend((0.30, 0.58, 0.22), (0.72, 0.90, 0.42), min(position[1] / 0.40, 1.0))

    @staticmethod
    def main() -> None:
        models = {"barrel": PropModels.barrel(), "crate": PropModels.crate(), "boat": PropModels.boat(), "dock": PropModels.dock()}
        models |= {"beacon": PropModels.beacon(), "cottage": PropModels.cottage(), "pole": PropModels.pole(), "palm": PropModels.palm()}
        models |= {"bush": PropModels.bush(), "boulder": PropModels.rock(7, (1.5, 1.05, 1.3)), "stone": PropModels.rock(21, (0.5, 0.36, 0.44)), "tuft": PropModels.tuft()}
        for name, model in models.items():
            data = model.glb(name.capitalize())
            (PropModels.FOLDER / f"{name}.glb").write_bytes(data)
            print(f"Wrote `{name}.glb` with {len(data)} bytes.")


if __name__ == "__main__":
    PropModels.main()
