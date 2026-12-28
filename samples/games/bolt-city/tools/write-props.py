"""Writes the props of the city, one file for each, into `content/models/props/`: the trees, what stands on the sidewalks, what a car knocks over, the parts of the relays and the weapons of the mechanic.

A prop stands on `y` 0 around its middle and faces positive `z`, besides the weapons, which point along negative `z` from their grip, and the rocket, which flies along it, and the bolt, the spring and the cell, which turn around their middle. The lamps have a material of their own, `streetlight`, which the game lights at night. Run it from the repository with `uv run samples/games/bolt-city/tools/write-props.py`. The same run always writes the same files.
"""

import math
from pathlib import Path

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape


class PropModels:
    """Builds and writes the props of the four districts."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models" / "props"
    NAMES = (
        "oak",
        "cypress",
        "palm",
        "bush",
        "lamp",
        "signal",
        "bench",
        "bin",
        "hydrant",
        "mailbox",
        "planter",
        "bollard",
        "cone",
        "crate",
        "barrel",
        "kiosk",
        "fountain",
        "boat",
        "parcel",
        "container",
        "parasol",
        "gear",
        "cell",
        "bolt",
        "spring",
        "launcher",
        "horn",
        "blower",
        "tube",
        "rocket",
    )

    # The colors in sRGB, from the palette of the style guide of the game.
    CREAM = (0.99, 0.92, 0.77)
    WHITE = (0.95, 0.95, 0.98)
    CORAL = (0.95, 0.45, 0.42)
    YELLOW = (1.0, 0.76, 0.22)
    MAGENTA = (0.93, 0.42, 0.70)
    ORANGE = (0.98, 0.52, 0.20)
    TEAL = (0.13, 0.55, 0.60)
    NAVY = (0.20, 0.23, 0.42)
    SKY = (0.55, 0.77, 0.92)
    WATER = (0.40, 0.76, 0.88)
    STONE = (0.72, 0.73, 0.78)
    STONE_DARK = (0.48, 0.49, 0.58)
    IRON = (0.25, 0.27, 0.40)
    STEEL = (0.80, 0.82, 0.88)
    WOOD = (0.76, 0.53, 0.33)
    WOOD_DARK = (0.55, 0.35, 0.22)
    BARK = (0.50, 0.34, 0.26)
    LEAF = (0.42, 0.70, 0.32)
    LEAF_DARK = (0.17, 0.45, 0.29)
    PINE = (0.25, 0.58, 0.38)
    PINE_DARK = (0.10, 0.36, 0.30)
    CARD = (0.86, 0.65, 0.42)

    @staticmethod
    def block(mesh: ColorMesh, size: tuple, place: tuple, color: tuple, radius: float = 0.03, part: str = "paint") -> None:
        """Adds a box that stands with its bottom at the height of its place, with a small bevel that catches the light."""
        x, y, z = place
        mesh.add(MeshShape.beveled_box(size, radius), ColorMesh.plain(color), (x, y + size[1] / 2, z), part=part)

    @staticmethod
    def plain(mesh: ColorMesh, size: tuple, place: tuple, color: tuple, without: tuple = (), part: str = "paint") -> None:
        """Adds a box with sharp edges for a part too small for a bevel, without the faces that another part hides."""
        x, y, z = place
        mesh.add(MeshShape.box(size, without=without), ColorMesh.plain(color), (x, y + size[1] / 2, z), part=part)

    @staticmethod
    def turned(mesh: ColorMesh, profile: list, color: tuple, place: tuple = (0.0, 0.0, 0.0), segments: int = 10, part: str = "paint") -> None:
        """Adds a profile of heights and radii turned around the upright line through the place. A point that comes twice makes a hard edge."""
        x, y, z = place
        mesh.revolve(profile, ColorMesh.plain(color), segments=segments, shape=lambda point: (point[0] + x, point[1] + y, point[2] + z), part=part)

    @staticmethod
    def drum(mesh: ColorMesh, radius: float, bottom: float, top: float, color: tuple, place: tuple = (0.0, 0.0, 0.0), segments: int = 10, part: str = "paint") -> None:
        """Adds an upright cylinder with hard edges."""
        PropModels.turned(mesh, [(bottom, 0.0), (bottom, radius), (bottom, radius), (top, radius), (top, radius), (top, 0.0)], color, place, segments, part)

    # The trees and the plants, whose crowns are a few round masses, light above and dark below.

    @staticmethod
    def oak() -> ColorMesh:
        mesh = ColorMesh()
        mesh.tube([(0.0, -0.1, 0.0), (0.04, 0.9, 0.02), (0.0, 1.8, 0.0), (0.05, 2.7, 0.0)], [0.30, 0.19, 0.16, 0.12], ColorMesh.plain(PropModels.BARK), segments=5)
        leaf = ColorMesh.two_tone(PropModels.LEAF, PropModels.LEAF_DARK, -0.1)
        for center, radii in (
            ((0.0, 3.6, 0.0), (1.55, 1.30, 1.50)),
            ((0.95, 3.0, 0.45), (0.95, 0.80, 0.90)),
            ((-0.90, 3.05, -0.35), (1.0, 0.85, 0.95)),
            ((-0.15, 3.0, 0.95), (0.85, 0.70, 0.80)),
            ((0.25, 4.5, -0.2), (0.95, 0.80, 0.90)),
        ):
            mesh.ellipsoid(center, radii, leaf, rings=5, segments=7)
        return mesh

    @staticmethod
    def cypress() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.drum(mesh, 0.14, -0.1, 0.8, PropModels.BARK, segments=5)
        leaf = ColorMesh.two_tone(PropModels.PINE, PropModels.PINE_DARK, 0.0)
        for bottom, radius, height in ((0.55, 1.05, 1.9), (1.65, 0.85, 1.8), (2.75, 0.62, 1.8)):
            profile = [(bottom + 0.12, 0.0), (bottom, radius * 0.75), (bottom + 0.10, radius), (bottom + height * 0.45, radius * 0.60), (bottom + height * 0.9, radius * 0.12), (bottom + height, 0.0)]
            mesh.revolve(profile, leaf, segments=7)
        return mesh

    @staticmethod
    def palm() -> ColorMesh:
        mesh = ColorMesh()
        trunk = [(0.0, -0.1, 0.0), (0.18, 1.2, 0.0), (0.28, 2.4, 0.0), (0.26, 3.6, 0.0), (0.12, 4.7, 0.0)]
        mesh.tube(trunk, [0.26, 0.17, 0.15, 0.13, 0.12], ColorMesh.plain(PropModels.CARD), segments=5)
        leaf = ColorMesh.two_tone(PropModels.LEAF, PropModels.LEAF_DARK, 0.0)
        for index in range(8):
            angle = 2 * math.pi * index / 8 + 0.2
            lift = 0.25 * (index % 2)
            mesh.surface(5, 4, lambda u, v, angle=angle, lift=lift: PropModels.frond((0.12, 4.75, 0.0), angle, lift, u, v), leaf)
        for index in range(3):
            angle = 2.1 * index
            mesh.ellipsoid((0.12 + 0.20 * math.cos(angle), 4.55, 0.20 * math.sin(angle)), (0.15, 0.16, 0.15), ColorMesh.plain(PropModels.WOOD_DARK), rings=4, segments=5)
        return mesh

    @staticmethod
    def frond(center: tuple, angle: float, lift: float, u: float, v: float) -> tuple:
        """Returns a point of a leaf of the palm, a flat blade that leaves the trunk upward and bends down to its tip."""
        along = 1.9 * u
        height = lift + 0.75 * math.sin(min(u * 2.2, math.pi)) - 1.05 * u * u
        wide = 0.34 * math.sin(math.pi * u) ** 0.7
        turn = 2 * math.pi * v
        side, thick = wide * math.sin(turn), 0.05 * math.sin(math.pi * u) * math.cos(turn) - 0.35 * abs(wide * math.sin(turn))
        return (center[0] + along * math.cos(angle) - side * math.sin(angle), center[1] + height + thick, center[2] + along * math.sin(angle) + side * math.cos(angle))

    @staticmethod
    def bush() -> ColorMesh:
        mesh = ColorMesh()
        leaf = ColorMesh.two_tone(PropModels.LEAF, PropModels.LEAF_DARK, -0.05)
        for center, radii in (((0.0, 0.45, 0.0), (0.75, 0.60, 0.65)), ((0.55, 0.32, 0.15), (0.50, 0.42, 0.45)), ((-0.55, 0.30, -0.10), (0.48, 0.40, 0.46))):
            mesh.ellipsoid(center, radii, leaf, rings=4, segments=7)
        for index in range(7):
            angle = 2.4 * index
            mesh.ellipsoid(
                (0.55 * math.cos(angle), 0.72 + 0.12 * (index % 3), 0.45 * math.sin(angle)),
                (0.07, 0.06, 0.07),
                ColorMesh.plain(PropModels.CORAL if index % 2 else PropModels.CREAM),
                rings=3,
                segments=5,
            )
        return mesh

    # What stands on the sidewalks.

    @staticmethod
    def lamp() -> ColorMesh:
        """A street lamp of 5 meters whose arm reaches over the street, toward positive `z`."""
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 0.20), (0.0, 0.20), (0.35, 0.16), (0.45, 0.075), (4.6, 0.055), (4.6, 0.0)], PropModels.NAVY, segments=6)
        mesh.tube([(0.0, 4.4, 0.0), (0.0, 4.95, 0.12), (0.0, 5.12, 0.55), (0.0, 5.05, 1.05)], [0.055, 0.055, 0.05, 0.05], ColorMesh.plain(PropModels.NAVY), segments=5)
        PropModels.turned(mesh, [(4.86, 0.0), (4.86, 0.34), (4.86, 0.34), (4.98, 0.30), (5.14, 0.12), (5.16, 0.0)], PropModels.TEAL, (0.0, 0.0, 1.15), 8)
        mesh.ellipsoid((0.0, 4.86, 1.15), (0.24, 0.13, 0.24), ColorMesh.plain(PropModels.CREAM), rings=4, segments=7, part="streetlight")
        return mesh

    @staticmethod
    def signal() -> ColorMesh:
        """A traffic light, whose three lenses have materials of their own, `red`, `amber` and `green`."""
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 0.16), (0.0, 0.16), (0.25, 0.12), (0.30, 0.06), (3.0, 0.06), (3.0, 0.0)], PropModels.IRON, segments=6)
        PropModels.block(mesh, (0.42, 1.20, 0.34), (0.0, 2.75, 0.0), PropModels.YELLOW, 0.06)
        for index, (part, color) in enumerate((("green", (0.35, 0.95, 0.55)), ("amber", (1.0, 0.75, 0.25)), ("red", (1.0, 0.32, 0.28)))):
            height = 2.97 + 0.37 * index
            mesh.ellipsoid((0.0, height, 0.17), (0.13, 0.13, 0.05), ColorMesh.plain(color), rings=4, segments=7, part=part)
            PropModels.plain(mesh, (0.32, 0.05, 0.22), (0.0, height + 0.13, 0.24), PropModels.IRON)
        return mesh

    @staticmethod
    def bench() -> ColorMesh:
        mesh = ColorMesh()
        for x in (-0.75, 0.75):
            PropModels.plain(mesh, (0.10, 0.44, 0.48), (x, 0.0, 0.0), PropModels.TEAL)
            PropModels.plain(mesh, (0.10, 0.50, 0.09), (x, 0.44, -0.22), PropModels.TEAL)
        for step in range(3):
            PropModels.plain(mesh, (1.9, 0.06, 0.13), (0.0, 0.44, 0.16 - 0.16 * step), PropModels.WOOD)
        for step in range(2):
            PropModels.plain(mesh, (1.9, 0.15, 0.05), (0.0, 0.58 + 0.19 * step, -0.17), PropModels.WOOD)
        return mesh

    @staticmethod
    def bin() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 0.24), (0.0, 0.24), (0.80, 0.30), (0.80, 0.30), (0.80, 0.0)], PropModels.TEAL, segments=8)
        PropModels.turned(mesh, [(0.80, 0.0), (0.80, 0.33), (0.86, 0.33), (0.98, 0.20), (1.02, 0.0)], PropModels.NAVY, segments=8)
        PropModels.turned(mesh, [(0.40, 0.0), (0.40, 0.285), (0.40, 0.285), (0.52, 0.295), (0.52, 0.295), (0.52, 0.0)], PropModels.CREAM, segments=8)
        return mesh

    @staticmethod
    def hydrant() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 0.20), (0.0, 0.20), (0.08, 0.20), (0.08, 0.13), (0.55, 0.13), (0.55, 0.17), (0.62, 0.17), (0.74, 0.10), (0.80, 0.0)], PropModels.CORAL, segments=8)
        for side in (-1, 1):
            mesh.limb((0.0, 0.42, 0.0), (0.20 * side, 0.42, 0.0), (0.075, 0.075), ColorMesh.plain(PropModels.CORAL), rings=5, segments=6)
            mesh.ellipsoid((0.23 * side, 0.42, 0.0), (0.04, 0.09, 0.09), ColorMesh.plain(PropModels.YELLOW), rings=3, segments=6)
        mesh.ellipsoid((0.0, 0.42, 0.14), (0.10, 0.10, 0.05), ColorMesh.plain(PropModels.YELLOW), rings=3, segments=6)
        return mesh

    @staticmethod
    def mailbox() -> ColorMesh:
        mesh = ColorMesh()
        for x in (-0.20, 0.20):
            for z in (-0.16, 0.16):
                PropModels.plain(mesh, (0.07, 0.28, 0.07), (x, 0.0, z), PropModels.NAVY)
        PropModels.block(mesh, (0.56, 0.80, 0.48), (0.0, 0.24, 0.0), PropModels.CORAL, 0.06)
        mesh.ellipsoid((0.0, 1.03, 0.0), (0.28, 0.17, 0.24), ColorMesh.plain(PropModels.CORAL), rings=5, segments=10)
        PropModels.plain(mesh, (0.38, 0.06, 0.04), (0.0, 0.84, 0.24), PropModels.NAVY)
        PropModels.plain(mesh, (0.26, 0.20, 0.03), (0.0, 0.50, 0.245), PropModels.CREAM)
        return mesh

    @staticmethod
    def planter() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.block(mesh, (1.8, 0.50, 0.60), (0.0, 0.0, 0.0), PropModels.STONE, 0.05)
        leaf = ColorMesh.two_tone(PropModels.LEAF, PropModels.LEAF_DARK, 0.0)
        for step in range(4):
            x = -0.62 + 0.41 * step
            mesh.ellipsoid((x, 0.60, 0.02 * (-1) ** step), (0.27, 0.24, 0.24), leaf, rings=4, segments=5)
            mesh.ellipsoid((x + 0.05, 0.83, 0.06), (0.08, 0.06, 0.08), ColorMesh.plain((PropModels.CORAL, PropModels.YELLOW)[step % 2]), rings=3, segments=4)
        return mesh

    @staticmethod
    def bollard() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 0.17), (0.0, 0.17), (0.10, 0.15), (0.55, 0.10), (0.62, 0.16), (0.72, 0.17), (0.80, 0.0)], PropModels.NAVY, segments=7)
        PropModels.turned(mesh, [(0.36, 0.0), (0.36, 0.125), (0.46, 0.118), (0.46, 0.0)], PropModels.CREAM, segments=7)
        return mesh

    # What a car or an explosion knocks over.

    @staticmethod
    def cone() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.plain(mesh, (0.42, 0.05, 0.42), (0.0, 0.0, 0.0), PropModels.ORANGE)
        for bottom, top, color in ((0.05, 0.24, PropModels.ORANGE), (0.24, 0.42, PropModels.WHITE), (0.42, 0.66, PropModels.ORANGE)):
            low, high = 0.165 - 0.20 * bottom, 0.165 - 0.20 * top
            PropModels.turned(mesh, [(bottom, 0.0), (bottom, low), (bottom, low), (top, high), (top, high), (top, 0.0)], color, segments=7)
        return mesh

    @staticmethod
    def crate() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.plain(mesh, (0.92, 0.92, 0.92), (0.0, 0.04, 0.0), PropModels.WOOD)
        for x in (-0.44, 0.44):
            for z in (-0.44, 0.44):
                PropModels.plain(mesh, (0.14, 1.0, 0.14), (x, 0.0, z), PropModels.WOOD_DARK)
        for y in (0.02, 0.84):
            for side in (-0.44, 0.44):
                PropModels.plain(mesh, (0.96, 0.14, 0.13), (0.0, y, side), PropModels.WOOD_DARK)
                PropModels.plain(mesh, (0.13, 0.14, 0.96), (side, y, 0.0), PropModels.WOOD_DARK)
        return mesh

    @staticmethod
    def barrel() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 0.29), (0.0, 0.29), (0.90, 0.29), (0.90, 0.29), (0.90, 0.0)], PropModels.TEAL, segments=10)
        for height in (0.0, 0.29, 0.58, 0.86):
            PropModels.turned(mesh, [(height, 0.0), (height, 0.31), (height + 0.05, 0.31), (height + 0.05, 0.0)], PropModels.YELLOW, segments=10)
        return mesh

    @staticmethod
    def parcel() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.block(mesh, (0.60, 0.42, 0.46), (0.0, 0.0, 0.0), PropModels.CARD, 0.03)
        PropModels.plain(mesh, (0.10, 0.44, 0.48), (0.0, -0.01, 0.0), PropModels.CORAL)
        PropModels.plain(mesh, (0.20, 0.02, 0.14), (0.18, 0.415, 0.08), PropModels.WHITE)
        return mesh

    # The landmarks of the districts.

    @staticmethod
    def kiosk() -> ColorMesh:
        """The workshop kiosk of the mechanic, where the game saves and the van comes back."""
        mesh = ColorMesh()
        PropModels.block(mesh, (3.0, 0.18, 2.4), (0.0, 0.0, 0.0), PropModels.STONE, 0.05)
        PropModels.block(mesh, (2.6, 1.05, 2.0), (0.0, 0.18, 0.0), PropModels.TEAL, 0.05)
        PropModels.block(mesh, (2.8, 0.10, 0.55), (0.0, 1.20, 1.10), PropModels.WOOD, 0.03)
        for x in (-1.2, 1.2):
            for z in (-0.9, 0.9):
                PropModels.plain(mesh, (0.14, 1.5, 0.14), (x, 1.15, z), PropModels.CREAM)
        PropModels.plain(mesh, (2.4, 1.3, 0.10), (0.0, 1.2, -0.92), PropModels.CREAM)
        for index in range(8):
            PropModels.plain(mesh, (0.40, 0.12, 2.9), (-1.4 + 0.40 * index, 2.60, 0.15), (PropModels.YELLOW, PropModels.CREAM)[index % 2])
            PropModels.plain(mesh, (0.40, 0.24, 0.08), (-1.4 + 0.40 * index, 2.44, 1.58), (PropModels.YELLOW, PropModels.CREAM)[index % 2])
        for step in range(3):
            PropModels.plain(mesh, (0.34, 0.26, 0.24), (-0.75 + 0.75 * step, 1.30, -0.65), (PropModels.CORAL, PropModels.SKY, PropModels.YELLOW)[step])
        mesh.add(PropModels.toothed_wheel(PropModels.toothed(8, 0.42, 0.58), 0.16, 0.16), ColorMesh.plain(PropModels.CORAL), (0.0, 3.35, 0.15))
        return mesh

    @staticmethod
    def fountain() -> ColorMesh:
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.0, 0.0), (0.0, 3.0), (0.0, 3.0), (0.55, 2.9), (0.55, 2.9), (0.60, 2.75), (0.55, 2.55), (0.55, 2.55), (0.15, 2.5), (0.15, 0.0)], PropModels.STONE, segments=16)
        PropModels.turned(mesh, [(0.16, 0.0), (0.16, 2.52), (0.42, 2.52), (0.42, 0.0)], PropModels.WATER, segments=16, part="gloss")
        PropModels.turned(mesh, [(0.1, 0.0), (0.1, 0.45), (0.8, 0.22), (1.6, 0.22), (1.75, 1.15), (1.95, 1.20), (1.95, 1.20), (1.90, 1.05), (1.78, 0.0)], PropModels.CREAM, segments=12)
        PropModels.turned(mesh, [(1.80, 0.0), (1.80, 1.02), (1.88, 1.02), (1.88, 0.0)], PropModels.WATER, segments=12, part="gloss")
        PropModels.turned(mesh, [(1.7, 0.0), (1.7, 0.16), (2.5, 0.10), (2.6, 0.30), (2.75, 0.22), (2.95, 0.0)], PropModels.CORAL, segments=10)
        return mesh

    @staticmethod
    def boat() -> ColorMesh:
        """A fishing boat of 7 meters that floats with its water line on `y` 0 and points along negative `z`."""
        mesh = ColorMesh()
        rows = [(-0.55, 0.05), (-0.45, 0.55), (0.0, 0.85), (0.70, 1.0), (0.82, 1.03), (0.82, 0.88), (0.45, 0.84), (0.45, 0.0)]
        mesh.surface(
            len(rows), 14, lambda u, v: PropModels.hull(rows, u, v), lambda position, normal: PropModels.CORAL if position[1] < 0.12 else PropModels.WHITE if position[1] < 0.68 else PropModels.TEAL
        )
        PropModels.block(mesh, (1.5, 1.45, 1.7), (0.0, 0.45, 0.9), PropModels.CREAM, 0.08)
        PropModels.plain(mesh, (1.56, 0.50, 1.76), (0.0, 1.20, 0.9), PropModels.SKY, part="gloss")
        PropModels.block(mesh, (1.9, 0.14, 2.1), (0.0, 1.88, 0.85), PropModels.CORAL, 0.05)
        PropModels.drum(mesh, 0.05, 1.9, 3.6, PropModels.WOOD_DARK, (0.0, 0.0, 1.3), 5)
        return mesh

    @staticmethod
    def hull(rows: list, u: float, v: float) -> tuple:
        """Returns a point of the hull of the boat, whose bow is pointed and whose deck is closed."""
        index = round(u * len(rows))
        if index == 0:
            return (0.0, rows[0][0], 0.3)
        height, wide = rows[index - 1]
        angle = 2 * math.pi * v
        across, along = math.sin(angle), math.cos(angle)
        length = 3.3 * (0.62 + 0.38 * wide) if wide else 0.0
        z = -along * length if along > 0 else -along * length * 0.86
        narrow = 1.0 - 0.55 * max(along, 0.0) ** 2
        lift = 0.35 * max(along, 0.0) ** 3 if height > 0.4 and wide else 0.0
        return (1.35 * wide * math.copysign(abs(across) ** 0.8, across) * narrow, height + lift, z)

    # The parts that the missions ask for, what a broken robot drops and the weapons.

    @staticmethod
    def toothed(teeth: int, root: float, tip: float) -> list:
        """Returns the outline of a gear, with four points for each tooth."""
        outline = []
        for tooth in range(teeth):
            for share, radius in ((0.0, root), (0.30, root), (0.42, tip), (0.82, tip)):
                angle = 2 * math.pi * (tooth + share) / teeth
                outline.append((radius * math.sin(angle), radius * math.cos(angle)))
        return outline

    @staticmethod
    def toothed_wheel(outline: list, hole: float, thick: float) -> dict:
        """Returns an upright gear with a hole, whose faces and teeth have hard edges."""
        mesh = MeshShape.empty()
        front, back = thick / 2, -thick / 2
        inner = [(x / math.hypot(x, y) * hole, y / math.hypot(x, y) * hole) for x, y in outline]
        for index in range(len(outline)):
            after = (index + 1) % len(outline)
            a, b, c, d = inner[index], inner[after], outline[after], outline[index]
            MeshShape.polygon(mesh, [(*point, front) for point in (a, b, c, d)])
            MeshShape.polygon(mesh, [(*point, back) for point in (d, c, b, a)])
            MeshShape.polygon(mesh, [(*d, front), (*c, front), (*c, back), (*d, back)])
            MeshShape.polygon(mesh, [(*b, front), (*a, front), (*a, back), (*b, back)])
        return mesh

    @staticmethod
    def gear() -> ColorMesh:
        mesh = ColorMesh()
        mesh.add(PropModels.toothed_wheel(PropModels.toothed(8, 0.36, 0.48), 0.14, 0.16), ColorMesh.plain(PropModels.YELLOW))
        return mesh

    @staticmethod
    def cell() -> ColorMesh:
        """A power cell of a relay, which glows in cyan."""
        mesh = ColorMesh()
        for bottom in (-0.42, 0.30):
            PropModels.drum(mesh, 0.24, bottom, bottom + 0.12, PropModels.NAVY)
        PropModels.turned(mesh, [(-0.31, 0.0), (-0.31, 0.18), (0.31, 0.18), (0.31, 0.0)], (0.45, 0.93, 1.0), part="relay")
        for index in range(3):
            angle = 2 * math.pi * index / 3
            mesh.limb(
                (0.21 * math.cos(angle), -0.34, 0.21 * math.sin(angle)), (0.21 * math.cos(angle), 0.34, 0.21 * math.sin(angle)), (0.03, 0.03), ColorMesh.plain(PropModels.YELLOW), rings=3, segments=5
            )
        return mesh

    @staticmethod
    def bolt() -> ColorMesh:
        """A big toy screw bolt, the reward that robots leave."""
        mesh = ColorMesh()
        PropModels.turned(mesh, [(0.06, 0.0), (0.06, 0.15), (0.06, 0.15), (0.17, 0.15), (0.17, 0.15), (0.20, 0.11), (0.20, 0.0)], PropModels.YELLOW, segments=6)
        PropModels.turned(mesh, [(-0.20, 0.0), (-0.20, 0.06), (-0.17, 0.08), (0.06, 0.08), (0.06, 0.0)], PropModels.STEEL, segments=6)
        for step in range(2):
            height = -0.15 + 0.09 * step
            PropModels.turned(mesh, [(height, 0.0), (height, 0.08), (height + 0.025, 0.098), (height + 0.05, 0.08), (height + 0.05, 0.0)], PropModels.STONE_DARK, segments=6)
        return mesh

    @staticmethod
    def spring() -> ColorMesh:
        mesh = ColorMesh()
        steps = 18
        points = [(0.10 * math.cos(math.tau * step / 6), -0.16 + 0.32 * step / steps, 0.10 * math.sin(math.tau * step / 6)) for step in range(steps + 1)]
        mesh.surface(steps + 2, 4, lambda u, v: PropModels.coil(points, 0.022, u, v), ColorMesh.plain(PropModels.STEEL))
        return mesh

    @staticmethod
    def coil(points: list, radius: float, u: float, v: float) -> tuple:
        """Returns a point of a wire around the middle line of a spring, whose ends close."""
        row = round(u * (len(points) + 1))
        x, y, z = points[min(max(row - 1, 0), len(points) - 1)]
        if row in (0, len(points) + 1):
            return (x, y, z)
        length = math.hypot(x, z)
        out, up = radius * math.cos(math.tau * v), radius * math.sin(math.tau * v)
        return (x + x / length * out, y + up, z + z / length * out)

    @staticmethod
    def container() -> ColorMesh:
        """A cargo container, 6 meters long, whose ribbed walls are white so an instance gives them its color."""
        mesh = ColorMesh()
        PropModels.plain(mesh, (2.36, 2.36, 5.96), (0.0, 0.12, 0.0), PropModels.WHITE, part="body")
        for x in (-1.2, 1.2):
            for z in (-2.95, 2.95):
                PropModels.plain(mesh, (0.16, 2.6, 0.16), (x, 0.0, z), PropModels.WHITE, part="body")
            for step in range(9):
                mesh.add(MeshShape.box((0.10, 2.16, 0.32), without=((0, 1, 0), (0, -1, 0))), ColorMesh.plain(PropModels.WHITE), (x, 1.30, -2.52 + 0.63 * step), part="body")
            for height in (0.0, 2.44):
                PropModels.plain(mesh, (0.14, 0.16, 5.9), (x, height, 0.0), PropModels.WHITE, part="body")
        for z in (-2.95, 2.95):
            for height in (0.0, 2.44):
                PropModels.plain(mesh, (2.4, 0.16, 0.14), (0.0, height, z), PropModels.WHITE, part="body")
        for x in (-0.75, -0.35, 0.35, 0.75):
            PropModels.plain(mesh, (0.06, 2.1, 0.06), (x, 0.25, 3.02), PropModels.STEEL)
            PropModels.plain(mesh, (0.16, 0.08, 0.10), (x, 1.05, 3.05), PropModels.NAVY)
        return mesh

    @staticmethod
    def parasol() -> ColorMesh:
        """A parasol of the beach with a towel beside it."""
        mesh = ColorMesh()
        PropModels.drum(mesh, 0.05, 0.0, 2.45, PropModels.WOOD, segments=6)
        for index in range(12):
            turns = [math.tau * (index + side) / 12 for side in (0, 1)]
            rim, bend = ([(reach * math.sin(turn), height, reach * math.cos(turn)) for turn in turns] for height, reach in ((1.95, 1.5), (2.27, 0.95)))
            cloth = MeshShape.empty()
            MeshShape.polygon(cloth, [rim[0], rim[1], bend[1], bend[0]])
            MeshShape.polygon(cloth, [bend[0], bend[1], (0.0, 2.5, 0.0)])
            MeshShape.polygon(cloth, [rim[1], rim[0], (0.0, 2.2, 0.0)])
            mesh.add(cloth, ColorMesh.plain((PropModels.CORAL, PropModels.WHITE)[index % 2]))
        mesh.ellipsoid((0.0, 2.52, 0.0), (0.09, 0.09, 0.09), ColorMesh.plain(PropModels.YELLOW), rings=4, segments=5)
        PropModels.plain(mesh, (0.8, 0.05, 1.8), (1.1, 0.0, 0.2), PropModels.TEAL)
        PropModels.plain(mesh, (0.8, 0.054, 0.25), (1.1, 0.0, -0.45), PropModels.CREAM)
        PropModels.plain(mesh, (0.8, 0.054, 0.25), (1.1, 0.0, 0.85), PropModels.CREAM)
        return mesh

    @staticmethod
    def launcher() -> ColorMesh:
        mesh = ColorMesh()
        steps = [(-0.22, 0.0), (-0.22, 0.055), (0.02, 0.07), (0.02, 0.05), (0.26, 0.05), (0.26, 0.07), (0.32, 0.075), (0.32, 0.045), (0.28, 0.0)]
        mesh.revolve(
            steps,
            lambda position, normal: PropModels.YELLOW if position[2] > -0.05 or position[2] < -0.25 else PropModels.TEAL,
            segments=8,
            shape=lambda point: (point[0], point[2] + 0.06, -point[1]),
        )
        mesh.ellipsoid((0.0, 0.06, -0.31), (0.035, 0.035, 0.02), ColorMesh.plain((0.45, 0.93, 1.0)), rings=3, segments=5, part="relay")
        PropModels.plain(mesh, (0.05, 0.16, 0.07), (0.0, -0.12, 0.03), PropModels.NAVY)
        PropModels.plain(mesh, (0.05, 0.05, 0.14), (0.0, 0.12, -0.02), PropModels.NAVY)
        return mesh

    @staticmethod
    def along(point: tuple) -> tuple:
        """Lays a turned profile down along negative `z`, over the grip of a weapon."""
        return (point[0], point[2] + 0.06, -point[1])

    @staticmethod
    def grip(mesh: ColorMesh, color: tuple) -> None:
        """Adds the grip of a weapon with its trigger."""
        PropModels.plain(mesh, (0.05, 0.16, 0.07), (0.0, -0.12, 0.03), color)
        PropModels.plain(mesh, (0.025, 0.05, 0.02), (0.0, -0.045, -0.035), PropModels.STEEL)

    @staticmethod
    def ring(bottom: float, top: float, inner: float, outer: float) -> list:
        """Returns the profile of a ring with hard edges around the barrel of a weapon, which keeps its color apart from that of the barrel."""
        return [(bottom, 0.0), (bottom, inner), (bottom, outer), (bottom, outer), (top, outer), (top, outer), (top, inner), (top, 0.0)]

    @staticmethod
    def horn() -> ColorMesh:
        """The bubble horn: a pink trumpet with a yellow lip over a round glass of soap."""
        mesh = ColorMesh()
        bell = [(-0.20, 0.0), (-0.20, 0.034), (-0.16, 0.034), (0.10, 0.045), (0.20, 0.07), (0.27, 0.115), (0.315, 0.165), (0.335, 0.17), (0.335, 0.14), (0.28, 0.085), (0.20, 0.0)]
        mesh.revolve(bell, lambda position, normal: PropModels.YELLOW if position[2] < -0.30 else PropModels.MAGENTA, segments=10, shape=PropModels.along)
        mesh.ellipsoid((0.0, 0.155, 0.02), (0.075, 0.07, 0.075), ColorMesh.two_tone((0.98, 0.80, 0.92), (0.90, 0.42, 0.72)), rings=5, segments=8)
        PropModels.drum(mesh, 0.03, 0.215, 0.245, PropModels.YELLOW, (0.0, 0.0, 0.02), segments=7)
        PropModels.grip(mesh, PropModels.NAVY)
        return mesh

    @staticmethod
    def blower() -> ColorMesh:
        """The frost blower: a white tank with a blue ring and a nozzle between fins of ice."""
        mesh = ColorMesh()
        ice = (0.62, 0.88, 1.0)
        tank = [(-0.24, 0.0), (-0.23, 0.05), (-0.18, 0.085), (0.04, 0.085), (0.10, 0.05), (0.22, 0.04), (0.22, 0.055), (0.34, 0.085), (0.34, 0.06), (0.26, 0.0)]
        mesh.revolve(tank, lambda position, normal: ice if position[2] < -0.21 else PropModels.WHITE, segments=10, shape=PropModels.along)
        mesh.revolve(PropModels.ring(-0.12, -0.06, 0.07, 0.092), ColorMesh.plain(PropModels.TEAL), segments=10, shape=PropModels.along)
        for step in range(5):
            angle = math.tau * (step + 0.5) / 5
            x, y = math.sin(angle), math.cos(angle)
            mesh.limb((0.06 * x, 0.06 + 0.06 * y, -0.20), (0.135 * x, 0.06 + 0.135 * y, -0.34), (0.022, 0.004), ColorMesh.plain(ice), rings=4, segments=5)
        PropModels.plain(mesh, (0.05, 0.05, 0.14), (0.0, 0.135, 0.06), PropModels.NAVY)
        PropModels.grip(mesh, PropModels.NAVY)
        return mesh

    @staticmethod
    def tube() -> ColorMesh:
        """The firework tube: a striped mortar of card with a brass mouth and the tip of a rocket in it."""
        mesh = ColorMesh()
        barrel = [(-0.24, 0.0), (-0.24, 0.076), (0.30, 0.076), (0.30, 0.06), (0.20, 0.0)]
        mesh.revolve(barrel, ColorMesh.plain(PropModels.CREAM), segments=10, shape=PropModels.along)
        for step in range(4):
            bottom = -0.15 + 0.11 * step
            mesh.revolve(PropModels.ring(bottom, bottom + 0.055, 0.07, 0.081), ColorMesh.plain(PropModels.CORAL), segments=10, shape=PropModels.along)
        for bottom, top, radius in ((-0.27, -0.21, 0.09), (0.27, 0.33, 0.098)):
            mesh.revolve(PropModels.ring(bottom, top, 0.066, radius), ColorMesh.plain(PropModels.YELLOW), segments=10, shape=PropModels.along)
        mesh.revolve([(0.18, 0.05), (0.30, 0.05), (0.40, 0.0)], ColorMesh.plain(PropModels.TEAL), segments=8, shape=PropModels.along)
        PropModels.plain(mesh, (0.03, 0.05, 0.03), (0.0, 0.135, -0.20), PropModels.NAVY)
        PropModels.grip(mesh, PropModels.WOOD_DARK)
        return mesh

    @staticmethod
    def rocket() -> ColorMesh:
        """A rocket of the firework tube, which flies along negative `z`, with four fins and a stick."""
        mesh = ColorMesh()
        body = [(-0.16, 0.0), (-0.16, 0.055), (0.12, 0.065), (0.12, 0.08), (0.28, 0.0)]
        mesh.revolve(body, lambda position, normal: PropModels.CORAL if position[2] < -0.11 else PropModels.CREAM, segments=10, shape=lambda point: (point[0], point[2], -point[1]))
        for turn in range(4):
            angle = math.tau * turn / 4
            x, y = math.sin(angle), math.cos(angle)
            mesh.limb((0.05 * x, 0.05 * y, 0.04), (0.13 * x, 0.13 * y, 0.19), (0.03, 0.012), ColorMesh.plain(PropModels.TEAL), rings=4, segments=5)
        mesh.limb((0.0, 0.0, 0.1), (0.0, 0.0, 0.5), (0.014, 0.012), ColorMesh.plain(PropModels.WOOD), rings=3, segments=5)
        return mesh

    @staticmethod
    def main() -> None:
        PropModels.FOLDER.mkdir(parents=True, exist_ok=True)
        for name in PropModels.NAMES:
            mesh = getattr(PropModels, name)()
            data = mesh.glb(name.title())
            count = sum(len(lists["indices"]) for lists in mesh.parts.values()) // 3
            (PropModels.FOLDER / f"{name}.glb").write_bytes(data)
            print(f"Wrote `{name}.glb` with {count} triangles in {len(data)} bytes.")


if __name__ == "__main__":
    PropModels.main()
