"""Writes the props of the island, one file for each, into `content/models/`: the oil barrel, the crate, the rowing boat, the dock, the beacon, the cottage of the camp, the pole with the lantern, the palm, the bush, the rocks and a tuft of grass.

Every prop is made for the game in one style: rounded shapes at their real size in meters, light from above painted into the colors of the vertices and one accent color on what the person can use. Run it from the repository with `uv run samples/games/lantern-cove/tools/write-props.py`. The same run always writes the same files.
"""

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
    def planks(light: tuple, dark: tuple, axis: int, width: float) -> Callable:
        """Returns the paint of boards of the width across an axis, which alternate between two tones."""
        return lambda position, normal: ColorMesh.blend(light, dark, 0.35 * (math.floor(position[axis] / width) % 2))

    @staticmethod
    def barrel() -> ColorMesh:
        """The barrel of oil, 0.8 meters tall around its middle, with iron hoops and a yellow band that marks what the person carries."""
        mesh = ColorMesh()
        profile = [(-0.36, 0.0), (-0.36, 0.235), (-0.375, 0.24), (-0.40, 0.25), (-0.40, 0.275)]
        profile += [(-0.36 + 0.72 * step / 24, 0.28 + 0.06 * math.cos(math.pi * (step / 24 - 0.5))) for step in range(25)]
        profile += [(0.40, 0.275), (0.40, 0.25), (0.375, 0.24), (0.36, 0.235), (0.36, 0.0)]
        mesh.revolve(profile, PropModels.barrel_color, segments=32)
        for height, radius in ((-0.27, 0.309), (-0.16, 0.330), (0.16, 0.330), (0.27, 0.309)):
            hoop = [(height - 0.025, radius - 0.02), (height - 0.022, radius + 0.010), (height + 0.022, radius + 0.010), (height + 0.025, radius - 0.02), (height - 0.025, radius - 0.02)]
            mesh.surface(4, 32, PropModels.ring(hoop), ColorMesh.plain(PropModels.IRON))
        mesh.ellipsoid((0.12, 0.37, 0.0), (0.045, 0.03, 0.045), ColorMesh.plain(PropModels.IRON), rings=6, segments=12)
        return mesh

    @staticmethod
    def ring(profile: list) -> Callable:
        """Returns the points of a profile turned around `y`, which closes on itself."""
        return lambda u, v: ColorMesh.profile_point(profile, u, v)

    @staticmethod
    def barrel_color(position: tuple, normal: tuple) -> tuple:
        if abs(position[1]) < 0.105:
            return PropModels.ACCENT
        stave = math.floor(math.atan2(position[0], position[2]) / (math.pi / 8))
        return ColorMesh.blend(PropModels.WOOD, PropModels.WOOD_DARK, 0.45 * (stave % 2))

    @staticmethod
    def crate() -> ColorMesh:
        """A crate of 0.7 meters with a frame of light wood, for the person to push and climb."""
        mesh = ColorMesh()
        mesh.add(MeshShape.rounded_box((0.64, 0.64, 0.64), 0.01, 1), PropModels.planks(PropModels.WOOD, PropModels.WOOD_DARK, 1, 0.16))
        for a in (-0.31, 0.31):
            for b in (-0.31, 0.31):
                mesh.add(MeshShape.rounded_box((0.70, 0.10, 0.10), 0.018, 2), ColorMesh.plain(PropModels.WOOD_LIGHT), (0.0, a * 0.97, b * 0.97))
                mesh.add(MeshShape.rounded_box((0.10, 0.51, 0.10), 0.018, 2), ColorMesh.plain(PropModels.WOOD_LIGHT), (a * 0.97, 0.0, b * 0.97))
                mesh.add(MeshShape.rounded_box((0.10, 0.10, 0.51), 0.018, 2), ColorMesh.plain(PropModels.WOOD_LIGHT), (a * 0.97, b * 0.97, 0.0))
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
    def add_planking(mesh: ColorMesh, sides: tuple, insets: tuple, floor: float, color: tuple) -> None:
        """Adds a part of the shell of the boat between two places across it: a closed board as thick as the two insets are apart, from the stern to the bow."""
        half = 12
        first, last = sides
        places = [(first + (last - first) * step / (half - 1), insets[0]) for step in range(half)]
        places += [(last - (last - first) * step / (half - 1), insets[1]) for step in range(half)]
        mesh.surface(40, 2 * half, lambda u, v: PropModels.hull_line(*places[round(v * 2 * half) % (2 * half)], floor, 1.78 - 3.72 * u), ColorMesh.plain(color))

    @staticmethod
    def boat() -> ColorMesh:
        """The rowing boat, 3.8 meters long with its bow toward negative `z`, a bench at the stern for the person and a floor for the barrels."""
        mesh = ColorMesh()
        PropModels.add_planking(mesh, (-0.90, 0.90), (0.0, 0.03), 0.0, PropModels.CREAM)
        PropModels.add_planking(mesh, (-0.97, 0.97), (0.03, 0.06), 0.28, PropModels.WOOD_LIGHT)
        for side in (-1.0, 1.0):
            PropModels.add_planking(mesh, (side * 0.90, side), (-0.012, 0.045), 0.0, PropModels.RED)
            rim = [PropModels.hull_line(side, 0.02, 0.0, 1.78 - 3.68 * step / 16) for step in range(17)]
            mesh.tube(rim, [0.036] * len(rim), ColorMesh.plain(PropModels.WOOD_DARK))
        mesh.limb((0.0, -0.02, -1.90), (0.0, 0.80, -1.99), (0.075, 0.065), ColorMesh.plain(PropModels.WOOD_DARK))
        width = PropModels.hull_width(1.76) * 2
        mesh.add(MeshShape.rounded_box((width - 0.02, 0.78, 0.08), 0.02, 2), ColorMesh.plain(PropModels.RED), (0.0, 0.05, 1.76))
        mesh.add(MeshShape.rounded_box((1.30, 0.06, 0.34), 0.02, 2), ColorMesh.plain(PropModels.WOOD), (0.0, 0.24, 1.28))
        mesh.add(MeshShape.rounded_box((2 * PropModels.hull_width(-0.98) - 0.16, 0.06, 0.24), 0.02, 2), ColorMesh.plain(PropModels.WOOD), (0.0, 0.34, -0.98))
        mesh.add(MeshShape.rounded_box((0.05, 0.62, 0.26), 0.02, 2), ColorMesh.plain(PropModels.WOOD_DARK), (0.0, -0.08, 1.92))
        mesh.limb((0.0, 0.46, 1.90), (0.0, 0.52, 1.52), (0.03, 0.026), ColorMesh.plain(PropModels.WOOD_DARK))
        mesh.limb((0.0, 0.76, -1.95), (0.0, 0.98, -1.95), (0.028, 0.022), ColorMesh.plain(PropModels.IRON))
        mesh.ellipsoid((0.0, 1.06, -1.95), (0.085, 0.10, 0.085), ColorMesh.plain(PropModels.GLOW), part="glow")
        mesh.revolve([(1.13, 0.0), (1.13, 0.11), (1.15, 0.115), (1.22, 0.03), (1.23, 0.0)], ColorMesh.plain(PropModels.IRON), shape=lambda point: (point[0], point[1], point[2] - 1.95))
        return mesh

    @staticmethod
    def dock() -> ColorMesh:
        """The dock, 2.4 meters wide and 8 long along `z` with its boards at `y` 0, on posts that reach down into the sand."""
        mesh = ColorMesh()
        for board in range(18):
            tone = PropModels.WOOD if board % 2 else PropModels.WOOD_LIGHT
            mesh.add(MeshShape.rounded_box((2.4 - 0.05 * (board % 3), 0.10, 0.415), 0.02, 2), ColorMesh.plain(tone), (0.0, -0.05, -3.78 + board * 0.4447))
        for side in (-1.0, 1.0):
            mesh.add(MeshShape.rounded_box((0.14, 0.16, 7.9), 0.02, 2), ColorMesh.plain(PropModels.WOOD_DARK), (side * 0.85, -0.18, 0.0))
            for place in (-3.6, -1.2, 1.2, 3.6):
                mesh.add(MeshShape.cylinder(0.11, 4.2, 14), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.18, -3.7, place))
                mesh.add(MeshShape.cylinder(0.125, 0.07, 14, 0.09), ColorMesh.plain(PropModels.CREAM), (side * 1.18, 0.5, place))
        return mesh

    @staticmethod
    def stones(position: tuple, normal: tuple) -> tuple:
        """The paint of a round wall of stones: rows with a darker joint, each stone in its own tone."""
        row = math.floor(position[1] / 0.42)
        turn = math.atan2(position[0], position[2]) / (2 * math.pi) * 10 + 0.5 * (row % 2)
        if position[1] / 0.42 - row < 0.10:
            return PropModels.STONE_DARK
        tone = (math.sin(row * 12.9 + math.floor(turn) * 78.2) * 43758.5) % 1.0
        return ColorMesh.blend(PropModels.STONE, PropModels.STONE_DARK, 0.45 * tone)

    @staticmethod
    def beacon() -> ColorMesh:
        """The beacon, a round tower of stone 3.4 meters tall with an iron bowl on top and a yellow ring at the height where the person pours the oil."""
        mesh = ColorMesh()
        tower = [(-1.0, 0.0), (-1.0, 1.32)]
        tower += [(0.042 * step, 1.30 - 0.0062 * step) for step in range(61)]
        tower += [(2.56, 1.08), (2.60, 1.10), (2.76, 1.10), (2.80, 1.06), (2.80, 0.0)]
        mesh.revolve(tower, PropModels.stones, segments=60)
        ring = [(1.02, 1.12), (1.02, 1.195), (1.14, 1.18), (1.14, 1.10), (1.02, 1.12)]
        mesh.surface(4, 48, PropModels.ring(ring), ColorMesh.plain(PropModels.ACCENT))
        bowl = [(2.78, 0.0), (2.78, 0.26), (2.95, 0.55), (3.20, 0.80), (3.36, 0.88), (3.40, 0.86), (3.36, 0.80), (3.18, 0.62), (3.10, 0.0)]
        mesh.revolve(bowl, ColorMesh.plain(PropModels.IRON), segments=36)
        for turn in range(5):
            angle = turn * 2.4
            start = (math.cos(angle) * 0.42, 3.16, math.sin(angle) * 0.42)
            end = (math.cos(angle + 2.6) * 0.30, 3.52, math.sin(angle + 2.6) * 0.30)
            mesh.limb(start, end, (0.085, 0.07), ColorMesh.plain(PropModels.WOOD_DARK))
        return mesh

    @staticmethod
    def cottage() -> ColorMesh:
        """The cottage of the camp, 3.6 by 3 meters with a red roof, a door toward `z` and two windows that glow."""
        mesh = ColorMesh()
        mesh.add(MeshShape.rounded_box((3.9, 0.7, 3.3), 0.08, 3), ColorMesh.plain(PropModels.STONE_DARK), (0.0, -0.10, 0.0))
        mesh.add(MeshShape.rounded_box((3.6, 2.2, 3.0), 0.06, 3), ColorMesh.plain(PropModels.CREAM), (0.0, 1.30, 0.0))
        for side in (-1.0, 1.0):
            for depth in (-1.48, 1.48):
                mesh.add(MeshShape.rounded_box((0.18, 2.22, 0.18), 0.03, 2), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.76, 1.30, depth))
        mesh.add(MeshShape.place(MeshShape.prism(3.5, 1.15, 2.96)), ColorMesh.plain(PropModels.CREAM), (0.0, 2.38, 0.0))
        for row in range(6):
            for side in (-1.0, 1.0):
                share = (row + 0.5) / 6
                tone = ColorMesh.blend(PropModels.RED, (0.70, 0.20, 0.22), 0.55 * (row % 2))
                board = PropModels.tilted(MeshShape.rounded_box((4.3, 0.12, 0.42), 0.03, 2), side * 0.66)
                mesh.add(board, ColorMesh.plain(tone), (0.0, 2.30 + 1.33 * (1 - share) + 0.03, side * 1.84 * share))
        mesh.add(MeshShape.rounded_box((4.34, 0.16, 0.26), 0.05, 3), ColorMesh.plain(PropModels.WOOD_DARK), (0.0, 3.66, 0.0))
        mesh.add(MeshShape.rounded_box((0.96, 1.70, 0.12), 0.05, 3), ColorMesh.plain(PropModels.WOOD_DARK), (0.0, 1.05, 1.50))
        mesh.add(MeshShape.rounded_box((0.80, 1.56, 0.12), 0.04, 3), PropModels.planks(PropModels.WOOD, PropModels.WOOD_DARK, 0, 0.2), (0.0, 1.02, 1.54))
        mesh.ellipsoid((0.28, 1.0, 1.62), (0.045, 0.045, 0.045), ColorMesh.plain(PropModels.ACCENT), rings=6, segments=10)
        for side in (-1.0, 1.0):
            mesh.add(MeshShape.rounded_box((0.74, 0.74, 0.10), 0.03, 2), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.12, 1.45, 1.50))
            mesh.add(MeshShape.rounded_box((0.58, 0.58, 0.10), 0.02, 2), ColorMesh.plain(PropModels.GLOW), (side * 1.12, 1.45, 1.525), part="glow")
            mesh.add(MeshShape.rounded_box((0.05, 0.58, 0.05), 0.01, 1), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.12, 1.45, 1.57))
            mesh.add(MeshShape.rounded_box((0.58, 0.05, 0.05), 0.01, 1), ColorMesh.plain(PropModels.WOOD_DARK), (side * 1.12, 1.45, 1.57))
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
        mesh.limb((0.0, -0.45, 0.0), (0.0, 0.78, 0.0), (0.024, 0.021), ColorMesh.plain(PropModels.WOOD_DARK))
        mesh.tube([(0.0, 0.76, 0.0), (0.0, 0.86, 0.02), (0.0, 0.90, 0.09), (0.0, 0.87, 0.17), (0.0, 0.81, 0.19)], [0.018, 0.018, 0.016, 0.015, 0.013], ColorMesh.plain(PropModels.IRON))
        mesh.revolve([(0.80, 0.0), (0.79, 0.03), (0.75, 0.085), (0.735, 0.088), (0.73, 0.0)], ColorMesh.plain(PropModels.IRON), segments=16, shape=PropModels.hung)
        mesh.revolve([(0.74, 0.0), (0.73, 0.062), (0.67, 0.074), (0.61, 0.062), (0.60, 0.0)], ColorMesh.plain(PropModels.GLOW), segments=16, shape=PropModels.hung, part="glow")
        mesh.revolve([(0.61, 0.0), (0.605, 0.075), (0.575, 0.072), (0.57, 0.0)], ColorMesh.plain(PropModels.IRON), segments=16, shape=PropModels.hung)
        return mesh

    @staticmethod
    def hung(point: tuple) -> tuple:
        return (point[0], point[1], point[2] + 0.19)

    @staticmethod
    def palm() -> ColorMesh:
        """A palm of 4.6 meters with a bent trunk, eight fronds that hang and three coconuts."""
        mesh = ColorMesh()
        path = [(0.9 * (step / 14) ** 1.7, -0.3 + 4.3 * step / 14, 0.0) for step in range(15)]
        mesh.tube(path, [0.23 - 0.10 * (step / 14) + (0.018 if step % 2 else 0.0) for step in range(15)], PropModels.trunk_color, 14)
        crown = path[-1]
        for leaf in range(8):
            angle = leaf * math.pi / 4 + 0.2 * (leaf % 2)
            PropModels.add_frond(mesh, crown, angle, 1.0 if leaf % 2 else 1.15, 0.55 if leaf % 2 else 0.30)
        for nut in range(3):
            angle = nut * 2.1 + 0.4
            mesh.ellipsoid((crown[0] + 0.17 * math.cos(angle), crown[1] - 0.14, 0.17 * math.sin(angle)), (0.115, 0.125, 0.115), ColorMesh.plain(PropModels.WOOD_DARK), rings=8, segments=12)
        return mesh

    @staticmethod
    def trunk_color(position: tuple, normal: tuple) -> tuple:
        return ColorMesh.blend(PropModels.TRUNK, PropModels.WOOD_DARK, 0.5 * (math.floor((position[1] + 0.3) / (4.3 / 14) + 0.5) % 2))

    @staticmethod
    def add_frond(mesh: ColorMesh, crown: tuple, angle: float, size: float, rise: float) -> None:
        """Adds a frond: a thin closed leaf that rises from the crown, hangs at its end and folds along its middle."""
        mesh.surface(16, 12, lambda u, v: PropModels.frond_point(crown, angle, size, rise, u, v), PropModels.frond_color)

    @staticmethod
    def frond_point(crown: tuple, angle: float, size: float, rise: float, u: float, v: float) -> tuple:
        along = 2.05 * size * u
        height = rise * along - 0.52 * along * along / size
        notch = 1.0 - 0.18 * (round(u * 16) % 2)
        half = 0.40 * size * math.sin(math.pi * min(u * 0.92 + 0.06, 1.0)) ** 0.7 * notch if 0.0 < u < 1.0 else 0.0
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
            mesh.ellipsoid((x, y, z), (radius, radius * 0.9, radius), PropModels.bush_color, rings=12, segments=16)
        for turn in range(7):
            angle, height = turn * 2.4, 0.42 + 0.06 * (turn % 4)
            reach = 0.44 - 0.10 * (turn % 3)
            mesh.ellipsoid((reach * math.cos(angle), height + 0.24, reach * math.sin(angle)), (0.045, 0.045, 0.045), ColorMesh.plain(PropModels.RED), rings=6, segments=8)
        return mesh

    @staticmethod
    def bush_color(position: tuple, normal: tuple) -> tuple:
        return ColorMesh.blend(PropModels.LEAF_DARK, PropModels.LEAF, ColorMesh.smooth(-0.2, 0.7, normal[1]) * ColorMesh.smooth(0.0, 0.5, position[1]))

    @staticmethod
    def rock(seed: int, size: tuple) -> ColorMesh:
        """A rock cut by flat planes out of a ball, so it stays closed and convex, gray with a cap of grass."""
        mesh = ColorMesh()
        randomness = random.Random(seed)
        planes = []
        for index in range(26):
            height = 1.0 - 2.0 * (index + 0.5) / 26
            angle = index * 2.39996
            reach = math.sqrt(1.0 - height * height)
            planes.append(((reach * math.cos(angle), height, reach * math.sin(angle)), randomness.uniform(0.74, 0.96)))
        mesh.surface(28, 40, lambda u, v: PropModels.cut_point(planes, size, u, v), PropModels.rock_color)
        return mesh

    @staticmethod
    def cut_point(planes: list, size: tuple, u: float, v: float) -> tuple:
        """Returns where the ray of a direction leaves the planes of a rock, in soft corners."""
        direction = ColorMesh.ellipsoid_point((0.0, 0.0, 0.0), (1.0, 1.0, 1.0), u, v)
        inverse = sum((max(VectorMath.dot(direction, normal), 0.0) / distance) ** 24 for normal, distance in planes) ** (1.0 / 24)
        return tuple(value / inverse * scale for value, scale in zip(direction, size, strict=True))

    @staticmethod
    def rock_color(position: tuple, normal: tuple) -> tuple:
        stone = ColorMesh.blend(PropModels.STONE_DARK, PropModels.STONE, ColorMesh.smooth(-0.5, 0.7, normal[1]))
        return ColorMesh.blend(stone, PropModels.GRASS, ColorMesh.smooth(0.90, 0.96, normal[1]))

    @staticmethod
    def tuft() -> ColorMesh:
        """A tuft of nine blades of grass up to 0.42 meters tall, dark at the root and light at the tip, which the wind bends."""
        mesh = ColorMesh()
        for blade in range(9):
            angle, reach = blade * 2.4, 0.035 * math.sqrt(blade)
            base = (reach * math.cos(angle), 0.0, reach * math.sin(angle))
            tall = 0.42 - 0.018 * blade
            lean = 0.10 + 0.012 * blade
            mesh.surface(5, 4, lambda u, v, base=base, angle=angle, tall=tall, lean=lean: PropModels.blade_point(base, angle, tall, lean, u, v), PropModels.blade_color)
        return mesh

    @staticmethod
    def blade_point(base: tuple, angle: float, tall: float, lean: float, u: float, v: float) -> tuple:
        turn = 2 * math.pi * v
        half = 0.026 * (1.0 - u) ** 0.7 if u > 0.0 else 0.0
        side, thick = half * math.cos(turn), half * 0.25 * math.sin(turn)
        out = lean * u * u + thick
        return (base[0] + out * math.cos(angle) - side * math.sin(angle), tall * u, base[2] + out * math.sin(angle) + side * math.cos(angle))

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
