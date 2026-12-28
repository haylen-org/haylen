"""Writes the buildings of the city, one file for each, into `content/models/buildings/`.

A building stands on `y` 0 around its middle with its front toward positive `z`. Its windows have a material of their own, `window`, which the game lights at night. Every floor is 3.2 meters high and every door 2.2, which suits the people of the city. Run it from the repository with `uv run samples/games/bolt-city/tools/write-buildings.py`. The same run always writes the same files.
"""

import math
from functools import partial
from itertools import pairwise
from pathlib import Path
from typing import ClassVar

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape
from haylen_art.srgb import Srgb


class BuildingModels:
    """Builds and writes the buildings of the four districts."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models" / "buildings"
    FLOOR = 3.2

    # The colors in sRGB, from the palette of the style guide of the game.
    CREAM = (0.99, 0.92, 0.77)
    WHITE = (0.95, 0.95, 0.98)
    BRICK = (0.80, 0.43, 0.34)
    BRICK_DARK = (0.62, 0.31, 0.28)
    PEACH = (0.97, 0.71, 0.53)
    MINT = (0.60, 0.83, 0.72)
    SKY = (0.55, 0.77, 0.92)
    LILAC = (0.70, 0.66, 0.88)
    TEAL = (0.13, 0.55, 0.60)
    NAVY = (0.20, 0.23, 0.42)
    CORAL = (0.95, 0.45, 0.42)
    STONE = (0.72, 0.73, 0.78)
    STONE_DARK = (0.48, 0.49, 0.58)
    IRON = (0.25, 0.27, 0.40)
    WOOD = (0.76, 0.53, 0.33)
    WOOD_DARK = (0.55, 0.35, 0.22)
    LEAF = (0.34, 0.65, 0.29)
    YELLOW = (1.0, 0.76, 0.22)
    GLASS = (0.42, 0.62, 0.78)

    # The files, each with the building it holds and the colors it paints over, so a street never repeats one house.
    FILES: ClassVar[dict[str, tuple]] = {
        "terrace": ("terrace", ()),
        "terrace-sea": ("terrace", ((BRICK, MINT), (PEACH, CREAM), (CREAM, SKY))),
        "terrace-rose": ("terrace", ((BRICK, LILAC), (PEACH, CORAL), (CREAM, PEACH))),
        "cafe": ("cafe", ()),
        "cafe-peach": ("cafe", ((MINT, PEACH),)),
        "clock-tower": ("clock_tower", ()),
        "tower": ("tower", ()),
        "tower-cream": ("tower", ((SKY, CREAM),)),
        "tower-mint": ("tower", ((SKY, MINT),)),
        "office": ("office", ()),
        "office-peach": ("office", ((LILAC, PEACH),)),
        "cinema": ("cinema", ()),
        "warehouse": ("warehouse", ()),
        "warehouse-brick": ("warehouse", ((TEAL, BRICK), (CORAL, NAVY))),
        "market": ("market", ()),
        "crane": ("crane", ()),
        "bandstand": ("bandstand", ()),
        "greenhouse": ("greenhouse", ()),
        "relay": ("relay", ()),
    }

    @staticmethod
    def block(mesh: ColorMesh, size: tuple, place: tuple, color: tuple, radius: float = 0.08, part: str = "paint") -> None:
        """Adds a box that stands with its bottom at the height of its place, with a bevel that catches the light."""
        x, y, z = place
        mesh.add(MeshShape.beveled_box(size, radius), ColorMesh.plain(color), (x, y + size[1] / 2, z), part=part)

    @staticmethod
    def plain_block(mesh: ColorMesh, size: tuple, place: tuple, color: tuple, without: tuple = (), part: str = "paint") -> None:
        """Adds a box with sharp edges for a part too small for a bevel, without the faces that another part hides."""
        x, y, z = place
        mesh.add(MeshShape.box(size, without=without), ColorMesh.plain(color), (x, y + size[1] / 2, z), part=part)

    @staticmethod
    def slab_point(size: tuple, corner: float, place: tuple, rows: list, u: float, v: float) -> tuple:
        """Returns a point around an upright slab, whose outline is a rectangle with corners of the radius `corner` in three steps."""
        reach, height = rows[round(u * (len(rows) - 1))]
        if not reach:
            return (place[0], place[1] + height, place[2])
        side, share = divmod(round(v * 16) % 16, 4)
        angle = math.pi / 2 * (side + share / 3)
        along = (1, 1), (1, -1), (-1, -1), (-1, 1)
        x = along[side][0] * (size[0] / 2 - corner) + corner * math.sin(angle)
        z = along[side][1] * (size[2] / 2 - corner) + corner * math.cos(angle)
        return (place[0] + x, place[1] + height, place[2] + z)

    @staticmethod
    def slab(mesh: ColorMesh, size: tuple, corner: float, place: tuple, color: tuple, part: str = "paint", capped: bool = True) -> None:
        """Adds a box with upright round corners, which stands with its bottom at the height of its place. A slab that is not `capped` has only its sides, for a band around a house."""
        tall = size[1]
        rows = [(1, 0.0), (1, tall), (1, tall), (0, tall)] if capped else [(1, 0.0), (1, tall)]
        mesh.surface(len(rows) - 1, 16, lambda u, v: BuildingModels.slab_point(size, corner, place, rows, u, v), ColorMesh.plain(color), part=part)

    @staticmethod
    def facing(side: str, size: tuple, along: float, out: float) -> tuple:
        """Returns the place on a side of a house, `along` the wall from its middle and `out` of it, and the normal of the wall."""
        width, depth = size
        if side in ("front", "back"):
            sign = 1 if side == "front" else -1
            return along, (depth / 2 + out) * sign, (0, 0, sign)
        sign = 1 if side == "right" else -1
        return (width / 2 + out) * sign, along, (sign, 0, 0)

    @staticmethod
    def panel(mesh: ColorMesh, side: str, house: tuple, along: float, height: float, size: tuple, color: tuple, out: float = 0.0, part: str = "paint", faces: str = "all") -> None:
        """Adds a flat box of a width, a height and a depth on a side of a house, whose middle lies `out` of the wall, without the back that the wall hides. The `faces` leave out more of it: `sides` keeps the front with its two sides, for a post between two floors, and `front` the front alone, for a pane."""
        x, z, normal = BuildingModels.facing(side, house, along, out)
        width, tall, deep = size
        hidden = [tuple(-value for value in normal)]
        if faces != "all":
            hidden += [(0, 1, 0), (0, -1, 0)]
        if faces == "front":
            hidden += [(0, 0, 1), (0, 0, -1)] if normal[0] else [(1, 0, 0), (-1, 0, 0)]
        BuildingModels.plain_block(mesh, (deep, tall, width) if normal[0] else (width, tall, deep), (x, height, z), color, tuple(hidden), part)

    @staticmethod
    def windows(mesh: ColorMesh, house: tuple, floors: range, count: tuple, size: tuple = (1.3, 1.7), frame: tuple = WHITE, base: float = 0.0) -> None:
        """Adds the windows of the floors on the four sides, `count` of them along the front and along the sides, each a pane in a frame over a sill."""
        for side in ("front", "back", "left", "right"):
            columns, length = (count[0], house[0]) if side in ("front", "back") else (count[1], house[1])
            for floor in floors:
                height = base + floor * BuildingModels.FLOOR + 0.85
                for column in range(columns):
                    along = (column - (columns - 1) / 2) * length / columns
                    BuildingModels.panel(mesh, side, house, along, height - 0.12, (size[0] + 0.24, size[1] + 0.24, 0.16), frame, 0.02)
                    BuildingModels.panel(mesh, side, house, along, height, (*size, 0.02), BuildingModels.GLASS, 0.10, "window", "front")
                    BuildingModels.panel(mesh, side, house, along, height - 0.22, (size[0] + 0.44, 0.13, 0.34), frame, 0.10)

    @staticmethod
    def door(mesh: ColorMesh, house: tuple, along: float, color: tuple, frame: tuple = CREAM, width: float = 1.3) -> None:
        BuildingModels.panel(mesh, "front", house, along, 0.0, (width + 0.36, 2.42, 0.20), frame, 0.03)
        BuildingModels.panel(mesh, "front", house, along, 0.08, (width, 2.16, 0.12), color, 0.10)
        BuildingModels.panel(mesh, "front", house, along, 1.25, (width * 0.55, 0.70, 0.04), BuildingModels.GLASS, 0.15, "window", "front")
        BuildingModels.panel(mesh, "front", house, along + width * 0.34, 1.0, (0.10, 0.10, 0.12), BuildingModels.YELLOW, 0.18)
        BuildingModels.panel(mesh, "front", house, along, 0.0, (width + 0.9, 0.12, 0.7), BuildingModels.STONE, 0.35)

    @staticmethod
    def shop(mesh: ColorMesh, house: tuple, along: float, width: float, colors: tuple) -> None:
        """Adds a shop window under a striped awning that leans over the sidewalk."""
        BuildingModels.panel(mesh, "front", house, along, 0.35, (width + 0.3, 2.15, 0.20), BuildingModels.CREAM, 0.03)
        BuildingModels.panel(mesh, "front", house, along, 0.60, (width, 1.70, 0.04), BuildingModels.GLASS, 0.12, "window", "front")
        BuildingModels.panel(mesh, "front", house, along, 0.10, (width + 0.5, 0.35, 0.42), colors[0], 0.14)
        BuildingModels.awning(mesh, along, width + 0.6, house[1] / 2, colors)

    @staticmethod
    def awning(mesh: ColorMesh, along: float, width: float, wall: float, colors: tuple) -> None:
        """Adds a striped cloth that leans from the wall over the sidewalk and hangs down at its front, closed below by its shade."""
        stripes = max(round(width / 0.55), 3)
        step = width / stripes
        back, front = (2.92, wall), (2.38, wall + 1.24)
        for index in range(stripes):
            left = along - width / 2 + step * index
            cloth = MeshShape.empty()
            MeshShape.polygon(cloth, [(left, *front), (left + step, *front), (left + step, *back), (left, *back)])
            MeshShape.polygon(cloth, [(left, front[0] - 0.26, front[1]), (left + step, front[0] - 0.26, front[1]), (left + step, *front), (left, *front)])
            mesh.add(cloth, ColorMesh.plain(colors[index % 2]))

        low, left, right = front[0] - 0.26, along - width / 2, along + width / 2
        shade = MeshShape.empty()
        MeshShape.polygon(shade, [(left, 2.60, wall), (right, 2.60, wall), (right, low, front[1]), (left, low, front[1])])
        MeshShape.polygon(shade, [(left, 2.60, wall), (left, low, front[1]), (left, *front), (left, *back)])
        MeshShape.polygon(shade, [(right, low, front[1]), (right, 2.60, wall), (right, *back), (right, *front)])
        mesh.add(shade, ColorMesh.plain(tuple(value * 0.8 for value in colors[0])))

    @staticmethod
    def lean(mesh: ColorMesh, shape: dict, angle: float, place: tuple, color: tuple) -> None:
        """Adds a shape turned around `x`, which lowers its front."""
        sine, cosine = math.sin(angle), math.cos(angle)
        turned = dict(shape)
        for key in ("positions", "normals"):
            turned[key] = [(x, y * cosine - z * sine, y * sine + z * cosine) for x, y, z in shape[key]]
        mesh.add(turned, ColorMesh.plain(color), place)

    @staticmethod
    def cornice(mesh: ColorMesh, house: tuple, height: float, color: tuple, reach: float = 0.35, tall: float = 0.35) -> None:
        BuildingModels.block(mesh, (house[0] + 2 * reach, tall, house[1] + 2 * reach), (0.0, height, 0.0), color)

    @staticmethod
    def gable(mesh: ColorMesh, house: tuple, height: float, rise: float, color: tuple, wall: tuple) -> None:
        """Adds a roof with its ridge along `x` that reaches over the walls, and the walls under its two ends."""
        width, depth = house
        mesh.add(MeshShape.prism(width - 0.02, rise, depth), ColorMesh.plain(wall), (0.0, height, 0.0))
        slope = math.atan2(rise, depth / 2)
        length = math.hypot(rise, depth / 2) + 0.7
        for side in (1.0, -1.0):
            slab = MeshShape.beveled_box((width + 0.9, 0.24, length), 0.08)
            middle = (length / 2 - 0.05) * math.cos(slope), rise + 0.12 - (length / 2 - 0.05) * math.sin(slope)
            BuildingModels.lean(mesh, slab, side * slope, (0.0, height + middle[1], side * middle[0]), color)
        BuildingModels.plain_block(mesh, (width + 1.0, 0.26, 0.46), (0.0, height + rise + 0.06, 0.0), color)

    @staticmethod
    def machines(mesh: ColorMesh, height: float, places: tuple) -> None:
        """Adds the machines of a flat roof, a box with a fan each."""
        for x, z in places:
            BuildingModels.plain_block(mesh, (1.8, 1.0, 1.4), (x, height, z), BuildingModels.STONE, ((0, -1, 0),))
            mesh.add(MeshShape.cylinder(0.48, 0.12, 8), ColorMesh.plain(BuildingModels.IRON), (x, height + 0.98, z))

    # The Old Town: brick houses with shops, warm colors and steep roofs.

    @staticmethod
    def terrace() -> ColorMesh:
        """Three narrow houses side by side, each in its own color and height."""
        mesh = ColorMesh()
        for index, (color, floors, shop) in enumerate(
            (
                (BuildingModels.BRICK, 3, (BuildingModels.TEAL, BuildingModels.CREAM)),
                (BuildingModels.PEACH, 4, (BuildingModels.CORAL, BuildingModels.CREAM)),
                (BuildingModels.CREAM, 3, (BuildingModels.NAVY, BuildingModels.CREAM)),
            )
        ):
            part, house = ColorMesh(), (6.4, 11.0)
            height = floors * BuildingModels.FLOOR
            BuildingModels.plain_block(part, (6.4, height, 11.0), (0.0, 0.0, 0.0), color, ((0, -1, 0), (0, 1, 0)))
            BuildingModels.windows(part, house, range(1, floors), (2, 0))
            BuildingModels.shop(part, house, -0.95, 2.9, shop)
            BuildingModels.door(part, house, 2.1, shop[0])
            BuildingModels.plain_block(part, (6.64, 0.22, 11.24), (0.0, BuildingModels.FLOOR - 0.12, 0.0), BuildingModels.WHITE)
            BuildingModels.gable(part, house, height, 3.0, BuildingModels.BRICK_DARK if index % 2 else BuildingModels.NAVY, color)
            BuildingModels.plain_block(part, (0.9, 2.2, 0.9), (1.9, height + 1.4, -1.6), BuildingModels.BRICK_DARK, ((0, -1, 0), (0, 1, 0)))
            BuildingModels.plain_block(part, (1.1, 0.22, 1.1), (1.9, height + 3.5, -1.6), BuildingModels.STONE)
            BuildingModels.join(mesh, part, (-6.4 + 6.4 * index, 0.0, 0.0))
        return mesh

    @staticmethod
    def join(mesh: ColorMesh, other: ColorMesh, offset: tuple) -> None:
        """Adds every part of another model, moved by the offset."""
        for name, lists in other.parts.items():
            target = mesh.lists(name)
            first = len(target["positions"])
            target["positions"].extend(tuple(value + move for value, move in zip(position, offset, strict=True)) for position in lists["positions"])
            for key in ("normals", "colors", "joints", "weights"):
                target[key].extend(lists[key])
            target["indices"].extend(first + index for index in lists["indices"])

    @staticmethod
    def cafe() -> ColorMesh:
        """A café of two floors with a wide awning and a terrace on its roof."""
        mesh, house = ColorMesh(), (13.0, 11.0)
        BuildingModels.block(mesh, (13.0, 6.4, 11.0), (0.0, 0.0, 0.0), BuildingModels.MINT, 0.15)
        BuildingModels.windows(mesh, house, range(1, 2), (4, 3))
        BuildingModels.shop(mesh, house, -2.4, 6.4, (BuildingModels.CORAL, BuildingModels.CREAM))
        BuildingModels.door(mesh, house, 3.9, BuildingModels.CORAL)
        BuildingModels.cornice(mesh, house, 6.3, BuildingModels.WHITE)
        ends = ((0, 1, 0), (0, -1, 0))
        for x in (-6.2, -2.07, 2.07, 6.2):
            for z in (-5.2, 5.2):
                BuildingModels.plain_block(mesh, (0.24, 0.95, 0.24), (x, 6.6, z), BuildingModels.WHITE, ends)
        for z in (-5.2, 5.2):
            BuildingModels.plain_block(mesh, (12.6, 0.14, 0.22), (0.0, 7.45, z), BuildingModels.WOOD)
        for x in (-6.2, 6.2):
            BuildingModels.plain_block(mesh, (0.22, 0.14, 10.6), (x, 7.45, 0.0), BuildingModels.WOOD)
        for x in (-3.6, 0.0, 3.6):
            BuildingModels.plain_block(mesh, (0.09, 2.3, 0.09), (x, 6.6, 1.0), BuildingModels.WOOD_DARK, ends)
            mesh.add(MeshShape.cone(1.5, 0.65, 8), ColorMesh.two_tone(BuildingModels.CORAL, BuildingModels.BRICK_DARK), (x, 8.7, 1.0))
            mesh.add(MeshShape.cylinder(0.6, 0.08, 8), ColorMesh.plain(BuildingModels.CREAM), (x, 7.3, 1.0))
        return mesh

    @staticmethod
    def on_clock(sine: float, cosine: float, point: tuple) -> tuple:
        """Returns the place of a point of a clock, which lies flat around its middle with its face up, on the wall of the tower that the angle names."""
        across, out, up = point[0], point[1] + 3.08, point[2]
        return (across * cosine + out * sine, 17.9 + up, out * cosine - across * sine)

    @staticmethod
    def hand(mesh: ColorMesh, place, turned: float, near: float, far: float, wide: float) -> None:
        """Adds a flat stroke on a clock, from `near` its middle to `far` from it along an angle, such as a hand or the mark of an hour."""
        sine, cosine = math.sin(turned), math.cos(turned)
        corners = [(along * sine + side * wide * cosine, 0.21, along * cosine - side * wide * sine) for along, side in ((near, -1), (near, 1), (far, 1), (far, -1))]
        stroke = MeshShape.empty()
        MeshShape.polygon(stroke, [place(corner) for corner in corners])
        mesh.add(stroke, ColorMesh.plain(BuildingModels.NAVY))

    @staticmethod
    def clock_tower() -> ColorMesh:
        """The clock tower of the square, 24 meters tall, which shows the way from afar."""
        mesh, house = ColorMesh(), (6.0, 6.0)
        ends = ((0, 1, 0), (0, -1, 0))
        BuildingModels.block(mesh, (7.0, 0.8, 7.0), (0.0, 0.0, 0.0), BuildingModels.STONE, 0.12)
        BuildingModels.plain_block(mesh, (6.0, 15.5, 6.0), (0.0, 0.0, 0.0), BuildingModels.BRICK, ends)
        for x in (-2.85, 2.85):
            for z in (-2.85, 2.85):
                BuildingModels.plain_block(mesh, (0.9, 15.6, 0.9), (x, 0.0, z), BuildingModels.CREAM, ends)
        BuildingModels.door(mesh, house, 0.0, BuildingModels.TEAL)
        BuildingModels.windows(mesh, house, range(1, 4), (1, 1), (0.9, 1.9))
        BuildingModels.cornice(mesh, house, 15.4, BuildingModels.CREAM, 0.6, 0.5)
        BuildingModels.plain_block(mesh, (6.2, 4.2, 6.2), (0.0, 15.8, 0.0), BuildingModels.CREAM, ends)
        for turn in range(4):
            angle = math.pi / 2 * turn
            place = partial(BuildingModels.on_clock, math.sin(angle), math.cos(angle))
            mesh.revolve([(0.0, 1.62), (0.20, 1.62), (0.20, 1.40), (0.16, 1.38)], ColorMesh.plain(BuildingModels.NAVY), segments=16, shape=place)
            mesh.revolve([(0.17, 1.40), (0.17, 0.0)], ColorMesh.plain(BuildingModels.CREAM), segments=16, shape=place, part="window")
            for mark in range(12):
                BuildingModels.hand(mesh, place, math.pi / 6 * mark, 1.10 if mark % 3 else 0.98, 1.27, 0.05 if mark % 3 else 0.08)
            BuildingModels.hand(mesh, place, -math.pi / 3, -0.12, 0.72, 0.085)
            BuildingModels.hand(mesh, place, math.pi / 3, -0.12, 1.05, 0.06)
        BuildingModels.cornice(mesh, house, 19.9, BuildingModels.TEAL, 0.6, 0.4)
        mesh.add(MeshShape.cone(4.4, 5.0, 4), ColorMesh.plain(BuildingModels.TEAL), (0.0, 20.2, 0.0))
        mesh.ellipsoid((0.0, 25.2, 0.0), (0.28, 0.28, 0.28), ColorMesh.plain(BuildingModels.YELLOW), rings=4, segments=6)
        return mesh

    # Downtown: tall towers in cool colors with bands of glass.

    @staticmethod
    def tower() -> ColorMesh:
        """A tower of 12 floors in two steps, with bands of windows and a lit crown."""
        mesh = ColorMesh()
        low, high = 7 * BuildingModels.FLOOR + 1.0, 5 * BuildingModels.FLOOR
        ends = ((0, 1, 0), (0, -1, 0))
        BuildingModels.plain_block(mesh, (17.0, low, 15.0), (0.0, 0.0, 0.0), BuildingModels.SKY, ends)
        BuildingModels.plain_block(mesh, (12.0, high, 10.5), (0.0, low, 0.0), BuildingModels.SKY, ends)
        BuildingModels.bands(mesh, (17.0, 15.0), 1.0, range(1, 7))
        BuildingModels.bands(mesh, (12.0, 10.5), low, range(5))
        BuildingModels.lobby(mesh, (17.0, 15.0), BuildingModels.NAVY)
        BuildingModels.cornice(mesh, (17.0, 15.0), low - 0.1, BuildingModels.WHITE, 0.25, 0.5)
        BuildingModels.cornice(mesh, (12.0, 10.5), low + high - 0.1, BuildingModels.WHITE, 0.25, 0.6)
        BuildingModels.block(mesh, (6.0, 2.4, 5.0), (0.0, low + high + 0.4, 0.0), BuildingModels.NAVY, 0.12)
        BuildingModels.plain_block(mesh, (6.3, 0.35, 5.3), (0.0, low + high + 1.8, 0.0), BuildingModels.CORAL, part="neon")
        mesh.tube([(0.0, low + high + 2.8, 0.0), (0.0, low + high + 8.0, 0.0)], [0.16, 0.06], ColorMesh.plain(BuildingModels.IRON), segments=5)
        BuildingModels.machines(mesh, low + 0.3, ((7.2, -4.6), (-7.2, 4.2)))
        return mesh

    @staticmethod
    def bands(mesh: ColorMesh, house: tuple, base: float, floors: range) -> None:
        """Adds a band of glass around each floor, cut by thin posts."""
        ends = ((0, 1, 0), (0, -1, 0))
        for floor in floors:
            height = base + floor * BuildingModels.FLOOR + 0.75
            BuildingModels.plain_block(mesh, (house[0] + 0.10, 1.85, house[1] + 0.10), (0.0, height, 0.0), BuildingModels.GLASS, ends, "window")
            BuildingModels.plain_block(mesh, (house[0] + 0.36, 0.20, house[1] + 0.36), (0.0, height - 0.20, 0.0), BuildingModels.WHITE)
        low, high = base + floors.start * BuildingModels.FLOOR + 0.6, base + floors.stop * BuildingModels.FLOOR - 0.4
        BuildingModels.posts(mesh, house, (0.34, high - low, 0.34), low, 2.9, 0.04)

    @staticmethod
    def posts(mesh: ColorMesh, house: tuple, size: tuple, low: float, apart: float, out: float, span: float = 0.97) -> None:
        """Adds upright posts around a house, about `apart` meters from each other over the share `span` of each wall, each with its front and its two sides."""
        for side, length in (("front", house[0]), ("back", house[0]), ("left", house[1]), ("right", house[1])):
            count = round(length / apart)
            for post in range(count + 1):
                BuildingModels.panel(mesh, side, house, (post / count - 0.5) * length * span, low, size, BuildingModels.WHITE, out, faces="sides")

    @staticmethod
    def lobby(mesh: ColorMesh, house: tuple, color: tuple) -> None:
        """Adds a tall ground floor of glass with a canopy over the door and a lit sign."""
        for side, length in (("front", house[0]), ("back", house[0]), ("left", house[1]), ("right", house[1])):
            BuildingModels.panel(mesh, side, house, 0.0, 0.35, (length * 0.86, 2.85, 0.14), BuildingModels.GLASS, 0.06, "window", "front")
        BuildingModels.posts(mesh, house, (0.30, 3.5, 0.40), 0.0, 4.2, 0.08, 0.86)
        BuildingModels.panel(mesh, "front", house, 0.0, 0.05, (2.6, 2.5, 0.16), color, 0.14)
        BuildingModels.panel(mesh, "front", house, 0.0, 2.85, (5.4, 0.32, 2.2), color, 1.05)
        BuildingModels.plain_block(mesh, (4.4, 0.50, 0.18), (0.0, 3.17, house[1] / 2 + 1.80), BuildingModels.CORAL, ((0, -1, 0),), "neon")

    @staticmethod
    def office() -> ColorMesh:
        """An office of six floors with round corners and planters on its roof."""
        mesh, house = ColorMesh(), (15.0, 13.0)
        height = 6 * BuildingModels.FLOOR + 0.8
        BuildingModels.slab(mesh, (15.0, height, 13.0), 0.95, (0.0, 0.0, 0.0), BuildingModels.LILAC, capped=False)
        BuildingModels.slab(mesh, (15.5, 0.5, 13.5), 1.2, (0.0, height, 0.0), BuildingModels.CREAM)
        for floor in range(1, 6):
            level = 0.8 + floor * BuildingModels.FLOOR
            BuildingModels.slab(mesh, (15.10, 1.7, 13.10), 0.99, (0.0, level + 0.75, 0.0), BuildingModels.GLASS, "window", False)
            BuildingModels.slab(mesh, (15.36, 0.16, 13.36), 1.12, (0.0, level + 0.60, 0.0), BuildingModels.WHITE)
        BuildingModels.lobby(mesh, house, BuildingModels.TEAL)
        for x in (-4.5, 0.0, 4.5):
            BuildingModels.plain_block(mesh, (3.2, 0.7, 1.4), (x, height + 0.5, 3.6), BuildingModels.WOOD, ((0, -1, 0),))
            mesh.ellipsoid((x, height + 1.4, 3.6), (1.5, 0.75, 0.7), ColorMesh.two_tone(BuildingModels.LEAF, (0.17, 0.44, 0.27)), rings=4, segments=8)
        BuildingModels.machines(mesh, height + 0.5, ((-3.5, -3.0), (3.5, -3.0)))
        return mesh

    @staticmethod
    def cinema() -> ColorMesh:
        """The cinema, with a tall lit sign and a canopy that glows at night."""
        mesh, house = ColorMesh(), (18.0, 15.0)
        BuildingModels.block(mesh, (18.0, 10.5, 15.0), (0.0, 0.0, 0.0), BuildingModels.NAVY, 0.25)
        BuildingModels.cornice(mesh, house, 10.3, BuildingModels.CORAL, 0.3, 0.6)
        BuildingModels.lobby(mesh, house, BuildingModels.CORAL)
        BuildingModels.block(mesh, (13.0, 1.9, 2.8), (0.0, 3.9, house[1] / 2 + 1.3), BuildingModels.CREAM, 0.15)
        for step in range(13):
            BuildingModels.panel(mesh, "front", house, -6.0 + step, 3.86, (0.28, 0.28, 0.28), BuildingModels.YELLOW, 2.75, "neon")
        for row in range(2):
            BuildingModels.panel(mesh, "front", house, 0.0, 4.45 + 0.60 * row, (9.0 - 2.0 * row, 0.30, 0.08), BuildingModels.NAVY, 2.72)
        BuildingModels.block(mesh, (2.2, 7.4, 0.9), (0.0, 6.2, house[1] / 2 + 0.6), BuildingModels.CORAL, 0.25)
        for step in range(5):
            BuildingModels.panel(mesh, "front", house, 0.0, 6.7 + 1.35 * step, (1.3, 0.85, 0.12), BuildingModels.CREAM, 1.10, "neon")
        return mesh

    # The Harbor: warehouses of boards, a fish market and a crane.

    @staticmethod
    def warehouse() -> ColorMesh:
        """A long warehouse with three gates and a roof of two slopes."""
        mesh, house = ColorMesh(), (20.0, 13.0)
        BuildingModels.plain_block(mesh, (20.0, 6.4, 13.0), (0.0, 0.0, 0.0), BuildingModels.TEAL, ((0, 1, 0), (0, -1, 0)))
        BuildingModels.block(mesh, (20.3, 1.0, 13.3), (0.0, 0.0, 0.0), BuildingModels.STONE)
        for side, length in (("front", 20.0), ("back", 20.0), ("left", 13.0), ("right", 13.0)):
            count = round(length / 2.2)
            for post in range(count + 1):
                BuildingModels.panel(mesh, side, house, (post / count - 0.5) * (length - 0.3), 0.9, (0.18, 5.4, 0.16), BuildingModels.NAVY, 0.0, faces="sides")
        for along in (-6.4, 0.0, 6.4):
            BuildingModels.panel(mesh, "front", house, along, 0.0, (4.4, 4.3, 0.30), BuildingModels.CREAM, 0.04)
            for step in range(5):
                BuildingModels.panel(mesh, "front", house, along, 0.10 + 0.80 * step, (3.8, 0.70, 0.16), BuildingModels.STONE, 0.16)
            BuildingModels.panel(mesh, "front", house, along, 4.75, (1.8, 0.8, 0.12), BuildingModels.GLASS, 0.06, "window")
        BuildingModels.gable(mesh, house, 6.4, 2.6, BuildingModels.CORAL, BuildingModels.TEAL)
        return mesh

    @staticmethod
    def market() -> ColorMesh:
        """The fish market: an open hall on posts with stalls full of ice."""
        mesh, house = ColorMesh(), (16.0, 11.0)
        ends = ((0, 1, 0), (0, -1, 0))
        BuildingModels.block(mesh, (16.4, 0.25, 11.4), (0.0, 0.0, 0.0), BuildingModels.STONE)
        BuildingModels.plain_block(mesh, (16.0, 4.2, 3.4), (0.0, 0.0, -3.8), BuildingModels.WHITE, ends)
        for x in (-7.6, -2.55, 2.55, 7.6):
            for z in (-1.4, 5.1):
                BuildingModels.plain_block(mesh, (0.45, 4.2, 0.45), (x, 0.2, z), BuildingModels.TEAL, ends)
        BuildingModels.cornice(mesh, house, 4.1, BuildingModels.WHITE, 0.2, 0.35)
        BuildingModels.gable(mesh, house, 4.4, 2.4, BuildingModels.TEAL, BuildingModels.WHITE)
        fish = (BuildingModels.CORAL, BuildingModels.SKY, BuildingModels.STONE)
        for index, x in enumerate((-5.0, 0.0, 5.0)):
            BuildingModels.block(mesh, (3.8, 0.95, 1.5), (x, 0.2, 2.6), BuildingModels.WOOD, 0.06)
            BuildingModels.plain_block(mesh, (3.6, 0.18, 1.3), (x, 1.12, 2.6), BuildingModels.WHITE, ((0, -1, 0),))
            for step in range(6):
                mesh.ellipsoid((x - 1.4 + 0.56 * step, 1.36, 2.6 + 0.16 * (-1) ** step), (0.13, 0.09, 0.34), ColorMesh.plain(fish[(index + step) % 3]), rings=3, segments=4)
            BuildingModels.panel(mesh, "front", (16.0, -1.9), x, 1.1, (2.4, 1.5, 0.12), BuildingModels.GLASS, -0.05, "window")
        BuildingModels.block(mesh, (3.4, 1.2, 0.3), (0.0, 4.9, house[1] / 2 + 0.35), BuildingModels.NAVY, 0.08)
        mesh.ellipsoid((-0.2, 5.5, 6.05), (0.95, 0.36, 0.10), ColorMesh.plain(BuildingModels.CREAM), rings=4, segments=8, part="neon")
        mesh.ellipsoid((0.95, 5.5, 6.05), (0.26, 0.40, 0.09), ColorMesh.plain(BuildingModels.CREAM), rings=4, segments=4, part="neon")
        return mesh

    @staticmethod
    def crane() -> ColorMesh:
        """The crane of the quay, 22 meters tall, whose arm reaches over the water along `z`."""
        mesh = ColorMesh()
        coral, iron = ColorMesh.plain(BuildingModels.CORAL), ColorMesh.plain(BuildingModels.IRON)
        for x in (-3.6, 3.6):
            for z in (-3.0, 3.0):
                BuildingModels.block(mesh, (1.5, 0.9, 1.9), (x, 0.0, z), BuildingModels.IRON, 0.2)
                mesh.tube([(x, 0.8, z), (x * 0.72, 11.5, z * 0.72)], [0.40, 0.34], coral, segments=4)
            mesh.tube([(x * 0.9, 4.4, -2.7), (x * 0.76, 9.8, 2.3)], [0.18, 0.18], coral, segments=4)
        BuildingModels.block(mesh, (6.6, 0.7, 5.6), (0.0, 11.2, 0.0), BuildingModels.CORAL, 0.15)
        BuildingModels.block(mesh, (3.8, 3.2, 4.2), (0.0, 11.9, -0.6), BuildingModels.CREAM, 0.25)
        BuildingModels.plain_block(mesh, (3.1, 1.3, 0.16), (0.0, 13.0, 1.52), BuildingModels.GLASS, ((0, 0, -1),), "window")
        BuildingModels.block(mesh, (3.4, 2.4, 2.4), (0.0, 12.0, -3.6), BuildingModels.IRON, 0.25)
        for x in (-0.65, 0.65):
            mesh.tube([(x, 14.9, 0.4), (x * 0.5, 21.4, 14.0)], [0.27, 0.20], coral, segments=4)
        for step in range(7):
            share = step / 6
            BuildingModels.plain_block(mesh, (1.5 - 0.7 * share, 0.2, 0.2), (0.0, 14.9 + 6.4 * share, 0.6 + 13.2 * share), BuildingModels.CORAL, ((1, 0, 0), (-1, 0, 0)))
        mesh.tube([(0.0, 15.0, -1.8), (0.0, 19.6, -2.2)], [0.25, 0.20], coral, segments=4)
        mesh.tube([(0.0, 19.5, -2.2), (0.0, 21.4, 13.8)], [0.05, 0.05], iron, segments=3)
        mesh.tube([(0.0, 21.2, 13.9), (0.0, 10.4, 13.9)], [0.05, 0.05], iron, segments=3)
        BuildingModels.block(mesh, (0.8, 0.9, 0.6), (0.0, 9.6, 13.9), BuildingModels.YELLOW, 0.12)
        hook = [(0.0, 9.6, 13.9), (0.0, 9.15, 13.9), (0.0, 8.85, 14.12), (0.0, 8.62, 14.02), (0.0, 8.58, 13.76), (0.0, 8.76, 13.56), (0.0, 8.98, 13.56)]
        mesh.tube(hook, [0.10, 0.10, 0.10, 0.10, 0.09, 0.07, 0.03], iron, 5)
        return mesh

    # The Park: a bandstand and a greenhouse.

    @staticmethod
    def bandstand() -> ColorMesh:
        """The bandstand of the park, 9 meters wide, open around."""
        mesh = ColorMesh()
        white, ends = ColorMesh.plain(BuildingModels.WHITE), ((0, 1, 0), (0, -1, 0))
        mesh.add(MeshShape.cylinder(4.6, 0.8, 8), ColorMesh.plain(BuildingModels.STONE))
        mesh.add(MeshShape.cylinder(4.3, 0.12, 8), ColorMesh.plain(BuildingModels.WOOD), (0.0, 0.8, 0.0))
        for step in range(8):
            angle = 2 * math.pi * step / 8
            x, z = 4.0 * math.sin(angle), 4.0 * math.cos(angle)
            BuildingModels.plain_block(mesh, (0.26, 3.2, 0.26), (x, 0.9, z), BuildingModels.WHITE, ends)
            following = 2 * math.pi * (step + 1) / 8
            if step not in (7, 0):
                mesh.tube([(x, 1.85, z), (4.0 * math.sin(following), 1.85, 4.0 * math.cos(following))], [0.09, 0.09], white, segments=4)
        mesh.add(MeshShape.cylinder(4.7, 0.35, 8), white, (0.0, 4.05, 0.0))
        mesh.add(MeshShape.cone(5.1, 2.6, 8), ColorMesh.plain(BuildingModels.TEAL), (0.0, 4.4, 0.0))
        mesh.ellipsoid((0.0, 7.1, 0.0), (0.3, 0.36, 0.3), ColorMesh.plain(BuildingModels.YELLOW), rings=4, segments=6)
        for step in range(2):
            BuildingModels.plain_block(mesh, (2.4, 0.27 * (step + 1), 0.5), (0.0, 0.0, 5.2 - 0.45 * step), BuildingModels.STONE, ((0, -1, 0),))
        return mesh

    @staticmethod
    def greenhouse() -> ColorMesh:
        """The greenhouse, a long vault of glass that glows at night."""
        mesh, white = ColorMesh(), ColorMesh.plain(BuildingModels.WHITE)
        BuildingModels.block(mesh, (14.4, 0.8, 8.4), (0.0, 0.0, 0.0), BuildingModels.STONE)
        mesh.surface(5, 16, lambda u, v: BuildingModels.vault(u, v, 3.9), ColorMesh.plain(BuildingModels.SKY), part="window")
        for step in range(5):
            x = -7.0 + 3.5 * step
            arc = [(x, 0.8 + 4.0 * math.sin(math.pi * share / 8), 4.0 * math.cos(math.pi * share / 8)) for share in range(9)]
            mesh.tube(arc, [0.10] * 9, white, 3)
        for angle in (0.5, 1.05, math.pi / 2, math.pi - 1.05, math.pi - 0.5):
            y, z = 0.8 + 4.0 * math.sin(angle), 4.0 * math.cos(angle)
            mesh.tube([(-7.05, y, z), (7.05, y, z)], [0.08, 0.08], white, segments=3)
        BuildingModels.panel(mesh, "right", (14.0, 8.0), 0.0, 0.0, (2.0, 2.9, 0.24), BuildingModels.WHITE, 0.10)
        BuildingModels.panel(mesh, "right", (14.0, 8.0), 0.0, 0.05, (1.6, 2.6, 0.10), BuildingModels.TEAL, 0.24)
        return mesh

    @staticmethod
    def vault(u: float, v: float, radius: float) -> tuple:
        """Returns a point of a half round vault along `x`, closed at both ends and below. Its first and last rings are the middles of its ends, and the rings beside them come twice, which keeps the edges of the ends sharp."""
        size = 1.0 if 0.1 < u < 0.9 else 0.0
        angle = 2 * math.pi * v
        return (-6.95 if u < 0.5 else 6.95, 0.8 + max(math.sin(angle), 0.0) * radius * size, math.cos(angle) * radius * size)

    @staticmethod
    def relay() -> ColorMesh:
        """A relay tower, 15 meters tall, which the player repairs. The rings around its mast have the material `relay`, whose light the game turns from red to the blue of a repaired one."""
        mesh, iron = ColorMesh(), ColorMesh.plain(BuildingModels.IRON)
        mesh.add(MeshShape.cylinder(2.4, 0.5, 10), ColorMesh.plain(BuildingModels.STONE))
        BuildingModels.block(mesh, (1.7, 2.0, 1.2), (0.0, 0.4, 1.3), BuildingModels.TEAL, 0.15)
        back = ((0, 0, -1),)
        BuildingModels.plain_block(mesh, (1.3, 0.8, 0.12), (0.0, 1.2, 1.90), BuildingModels.NAVY, back)
        BuildingModels.plain_block(mesh, (0.5, 0.35, 0.10), (-0.30, 1.40, 1.96), BuildingModels.CREAM, back, "relay")
        for x in (0.15, 0.42):
            BuildingModels.plain_block(mesh, (0.15, 0.15, 0.10), (x, 1.52, 1.97), BuildingModels.YELLOW, back)
        for step in range(3):
            angle = 2 * math.pi * step / 3 + math.pi
            foot, top = (1.9 * math.sin(angle), 0.4, 1.9 * math.cos(angle)), (0.32 * math.sin(angle), 10.6, 0.32 * math.cos(angle))
            mesh.tube([foot, top], [0.19, 0.14], ColorMesh.plain(BuildingModels.YELLOW), segments=5)
        for level in range(1, 5):
            reach, height = 1.9 - 1.58 * level * 2.1 / 10.2, 0.4 + 2.1 * level
            corners = [(reach * math.sin(turn), height, reach * math.cos(turn)) for turn in (2 * math.pi * step / 3 + math.pi for step in range(4))]
            for first, second in pairwise(corners):
                mesh.tube([first, second], [0.08, 0.08], iron, segments=3)
        mesh.tube([(0.0, 10.0, 0.0), (0.0, 14.6, 0.0)], [0.20, 0.12], iron, segments=6)
        for height, radius in ((11.4, 1.05), (12.5, 0.80), (13.5, 0.55)):
            ring = [(height + 0.14 * math.sin(math.pi / 2 * step), radius + 0.14 * math.cos(math.pi / 2 * step)) for step in range(5)]
            mesh.surface(4, 14, lambda u, v, ring=ring: ColorMesh.profile_point(ring, u, v), ColorMesh.plain(BuildingModels.CREAM), part="relay")
            for step in range(3):
                angle = 2 * math.pi * step / 3
                mesh.tube([(0.0, height, 0.0), (radius * math.sin(angle), height, radius * math.cos(angle))], [0.05, 0.05], iron, segments=3)
        mesh.ellipsoid((0.0, 14.8, 0.0), (0.28, 0.28, 0.28), ColorMesh.plain(BuildingModels.CREAM), rings=5, segments=8, part="relay")
        return mesh

    @staticmethod
    def shade(mesh: ColorMesh) -> None:
        """Bakes the shade that gathers around the foot of a building into the colors of its lowest vertices."""
        for lists in mesh.parts.values():
            for index, (position, color) in enumerate(zip(lists["positions"], lists["colors"], strict=True)):
                light = 0.68 + 0.32 * ColorMesh.smooth(0.0, 2.5, position[1])
                lists["colors"][index] = tuple(value * light for value in color[:3]) + tuple(color[3:])

    @staticmethod
    def repaint(mesh: ColorMesh, colors: tuple) -> None:
        """Paints over the colors of a building, each pair a color with the one that takes its place."""
        places = {Srgb.linear_color(first): Srgb.linear_color(second) for first, second in colors}
        for lists in mesh.parts.values():
            lists["colors"] = [places.get(color, color) for color in lists["colors"]]

    @staticmethod
    def main() -> None:
        BuildingModels.FOLDER.mkdir(parents=True, exist_ok=True)
        for name, (building, colors) in BuildingModels.FILES.items():
            mesh = getattr(BuildingModels, building)()
            BuildingModels.repaint(mesh, colors)
            BuildingModels.shade(mesh)
            data = mesh.glb(name.replace("-", " ").title())
            count = sum(len(lists["indices"]) for lists in mesh.parts.values()) // 3
            (BuildingModels.FOLDER / f"{name}.glb").write_bytes(data)
            print(f"Wrote `{name}.glb` with {count} triangles in {len(data)} bytes.")


if __name__ == "__main__":
    BuildingModels.main()
