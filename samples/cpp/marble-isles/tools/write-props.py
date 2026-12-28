"""Writes the models of the course furniture into `content/models/`, one file for each: the plants, the buildings, the clouds and everything that the marble meets.

The models that stand still, which the game draws as many copies, go into the folder `still`, and the ones with parts that move into the folder `moving`. A prop stands on `y` 0 around its middle and faces negative `z`. The coin turns around its middle, and the parts that move are nodes of their own: `wheel` of the fan and of the windmill, `cap` of the bumper and `flag` of the checkpoint. Every model has a budget of triangles, and the script stops at one that passes it. Run it from the repository with `uv run samples/cpp/marble-isles/tools/write-props.py`. The same run always writes the same files.
"""

import itertools
import math
import random
import sys
from pathlib import Path
from typing import ClassVar

from low_poly import LowPoly
from painted_mesh import PaintedMesh

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape
from haylen_art.toy_parts import ToyParts
from haylen_art.vector_math import VectorMath


class WriteProps:
    """Builds and writes the props of every course."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models"

    # The most triangles of each model, which a modest phone and an old TV carry in the numbers that a course shows.
    STILL: ClassVar[dict[str, int]] = {
        "oak": 250,
        "maple": 250,
        "blossom": 250,
        "pine": 220,
        "fir": 220,
        "bush": 160,
        "rock": 130,
        "flowers": 130,
        "tuft": 24,
        "toadstool": 190,
        "crystal": 100,
        "lantern": 100,
        "cottage": 300,
        "cloud": 210,
        "coin": 60,
        "pad": 140,
    }
    MOVING: ClassVar[dict[str, int]] = {"windmill": 300, "balloon": 300, "bumper": 220, "fan": 160, "deck": 120, "checkpoint": 120, "gate": 300}

    # The colors in sRGB, from the palette of the style guide of the game.
    CREAM = (0.99, 0.94, 0.82)
    WHITE = (0.97, 0.97, 1.0)
    CORAL = (0.96, 0.42, 0.38)
    BRICK = (0.76, 0.26, 0.28)
    RED = (0.90, 0.24, 0.24)
    YELLOW = (1.0, 0.79, 0.24)
    GOLD = (1.0, 0.74, 0.16)
    AMBER = (0.93, 0.55, 0.10)
    BLUE = (0.18, 0.53, 0.96)
    TEAL = (0.13, 0.62, 0.66)
    NAVY = (0.18, 0.20, 0.36)
    BARK = (0.52, 0.35, 0.26)
    WOOD = (0.80, 0.56, 0.34)
    WOOD_DARK = (0.50, 0.33, 0.22)
    STONE = (0.72, 0.70, 0.80)
    STONE_LIGHT = (0.82, 0.80, 0.90)
    STONE_DARK = (0.46, 0.43, 0.58)
    LEAF = (0.52, 0.80, 0.29)
    LEAF_DARK = (0.18, 0.52, 0.27)
    GLASS = (1.0, 0.86, 0.52)
    UP = (0.0, 1.0, 0.0)
    LEVEL = ((1.0, 0.0, 0.0), (0.0, 0.0, 1.0))

    @staticmethod
    def gradient(light: tuple, dark: tuple, bottom: float, top: float):
        """Returns a paint that runs from dark to light over the height of a model and darkens what looks down, so a few round masses read as one crown."""
        return lambda position, normal: ColorMesh.blend(dark, light, min(max(0.72 * (position[1] - bottom) / (top - bottom) + 0.28 + 0.34 * normal[1], 0.0), 1.0))

    # The plants, whose crowns are a few round masses.

    @staticmethod
    def broadleaf(light: tuple, dark: tuple) -> ColorMesh:
        mesh = ColorMesh()
        LowPoly.post(mesh, (0.0, -0.2, 0.0), (0.02, 0.45, 0.0), (0.34, 0.20), WriteProps.BARK)
        LowPoly.post(mesh, (0.02, 0.45, 0.0), (0.05, 2.5, 0.0), (0.20, 0.13), WriteProps.BARK)
        masses = (
            ((0.0, 3.50, 0.0), (1.40, 1.25, 1.34), 2),
            ((0.72, 2.84, 0.40), (1.05, 0.88, 1.00), 2),
            ((-0.78, 2.86, 0.06), (1.06, 0.90, 1.00), 2),
            ((0.05, 2.82, -0.58), (1.02, 0.86, 1.02), 2),
        )
        LowPoly.clump(mesh, masses, WriteProps.gradient(light, dark, 2.0, 4.7), dark)
        return mesh

    @staticmethod
    def oak() -> ColorMesh:
        return WriteProps.broadleaf(WriteProps.LEAF, WriteProps.LEAF_DARK)

    @staticmethod
    def maple() -> ColorMesh:
        return WriteProps.broadleaf((0.98, 0.64, 0.24), (0.80, 0.30, 0.18))

    @staticmethod
    def blossom() -> ColorMesh:
        return WriteProps.broadleaf((1.0, 0.72, 0.85), (0.82, 0.38, 0.62))

    @staticmethod
    def conifer(tip: tuple, edge: tuple) -> ColorMesh:
        """A trunk under three skirts of branches, whose color runs from their edges to their tips."""
        mesh = ColorMesh()
        LowPoly.post(mesh, (0.0, -0.2, 0.0), (0.0, 1.0, 0.0), (0.24, 0.15), WriteProps.BARK)
        for tier, (bottom, radius, height) in enumerate(((0.55, 1.22, 1.75), (1.55, 0.98, 1.65), (2.55, 0.72, 1.95))):
            profile = [(bottom + 0.22, 0.0), (bottom, radius), (bottom, radius), (bottom + 0.30, radius * 0.74), (bottom + height, 0.0)]
            mesh.revolve(
                profile,
                lambda position, normal, bottom=bottom, height=height: WriteProps.branch(position, normal, (bottom, height), (tip, edge)),
                segments=14,
                shape=lambda point, tier=tier: WriteProps.scallop(point, tier),
            )
        return mesh

    @staticmethod
    def branch(position: tuple, normal: tuple, skirt: tuple, colors: tuple) -> tuple:
        """Returns the color of a point of a skirt, a pair of its foot and its height: the edge, the tip above it and a dark lower side."""
        bottom, height = skirt
        tip, edge = colors
        if normal[1] < 0.0:
            return ColorMesh.blend(tip, WriteProps.NAVY, 0.35)
        return ColorMesh.blend(edge, tip, ColorMesh.smooth(0.02, 0.50, (position[1] - bottom) / height))

    @staticmethod
    def scallop(point: tuple, tier: int) -> tuple:
        """Bends the edge of a skirt of branches up and down."""
        x, y, z = point
        reach = math.hypot(x, z)
        return (x, y - 0.12 * reach * math.cos(math.atan2(z, x) * 5 + tier * 1.4), z)

    @staticmethod
    def pine() -> ColorMesh:
        return WriteProps.conifer((0.10, 0.42, 0.34), (0.20, 0.66, 0.42))

    @staticmethod
    def fir() -> ColorMesh:
        """A fir whose branches carry snow at their edges."""
        return WriteProps.conifer((0.24, 0.48, 0.62), WriteProps.WHITE)

    @staticmethod
    def bush() -> ColorMesh:
        mesh = ColorMesh()
        leaf = WriteProps.gradient(WriteProps.LEAF, WriteProps.LEAF_DARK, -0.1, 0.8)
        masses = (((-0.18, 0.30, 0.0), (0.66, 0.54, 0.60), 2), ((0.44, 0.22, 0.12), (0.50, 0.42, 0.46), 2))
        LowPoly.clump(mesh, masses, leaf, WriteProps.LEAF_DARK, floor=-0.02)
        for x, y, z in ((-0.42, 0.78, -0.14), (0.02, 0.76, -0.24), (0.50, 0.63, -0.10)):
            LowPoly.lump(mesh, (x, y, z), (0.075, 0.07, 0.075), ColorMesh.plain(WriteProps.CORAL), 2, 4)
        return mesh

    @staticmethod
    def rock() -> ColorMesh:
        mesh = ColorMesh()
        stone = WriteProps.gradient((0.78, 0.76, 0.86), WriteProps.STONE_DARK, -0.05, 0.55)
        masses = (((0.0, 0.20, 0.0), (0.60, 0.46, 0.50), 2), ((0.50, 0.10, 0.22), (0.32, 0.26, 0.30), 2))
        LowPoly.clump(mesh, masses, stone, WriteProps.STONE_DARK, floor=-0.02)
        return mesh

    @staticmethod
    def flowers() -> ColorMesh:
        """Five flowers, each of five broad petals around a yellow middle on a thin stem."""
        mesh = ColorMesh()
        chance = random.Random(4)
        for index in range(5):
            angle, reach, height = 2.4 * index, 0.12 + 0.07 * index, chance.uniform(0.24, 0.40)
            top = (reach * 1.2 * math.cos(angle), height, reach * 1.2 * math.sin(angle))
            LowPoly.post(mesh, (reach * math.cos(angle), -0.05, reach * math.sin(angle)), top, (0.022, 0.014), WriteProps.LEAF_DARK, 3)
            color = (WriteProps.CREAM, WriteProps.CORAL, (1.0, 0.62, 0.30))[index % 3]
            for petal in range(5):
                turn = math.tau * petal / 5 + index
                corners = [
                    (top[0] + size * math.cos(turn + bend), height + 0.012 + 0.22 * size, top[2] + size * math.sin(turn + bend))
                    for bend, size in ((0.0, 0.022), (-0.52, 0.092), (-0.20, 0.132), (0.20, 0.132), (0.52, 0.092))
                ]
                LowPoly.disc(mesh, corners, WriteProps.UP, color, 0.25)
            LowPoly.disc(mesh, LowPoly.circle((top[0], height + 0.040, top[2]), WriteProps.LEVEL, 0.042, 5), WriteProps.UP, WriteProps.YELLOW, 0.4)
        return mesh

    @staticmethod
    def tuft() -> ColorMesh:
        """Six blades of grass of three sides, dark at the root and white at the tip, which each course tints in the color of its ground."""
        mesh = ColorMesh()
        chance = random.Random(9)
        lists = mesh.lists("paint")
        for index in range(6):
            angle, lean, height = 2.4 * index, chance.uniform(0.06, 0.17), chance.uniform(0.17, 0.32)
            foot = (0.06 * math.cos(angle), 0.0, 0.06 * math.sin(angle))
            tip = (foot[0] + lean * math.cos(angle), height, foot[2] + lean * math.sin(angle))
            first = len(lists["positions"])
            for corner in (*LowPoly.circle(foot, WriteProps.LEVEL, 0.036, 3), tip):
                normal = VectorMath.normalize((corner[0] - foot[0], 0.05, corner[2] - foot[2]))
                mesh.vertex(lists, corner, normal, lambda position, _normal: ColorMesh.blend((0.74, 0.78, 0.72), (1.0, 1.0, 1.0), min(position[1] / 0.2, 1.0)))
            for step in range(3):
                LowPoly.face(lists, (first + step, first + (step + 1) % 3, first + 3))
        return mesh

    @staticmethod
    def cap(mesh: ColorMesh, foot: float, radius: float, height: float, segments: int, middle: tuple = (0.0, 0.0)) -> None:
        """Adds the round cap of a mushroom, which wears the picture of its model."""
        lean = 0.10 * height
        profile = [(foot + height, 0.0), (foot + height * 0.84, radius * 0.54), (foot + height * 0.46, radius * 0.90), (foot, radius), (foot, radius), (foot - lean, radius * 0.72), (foot, 0.0)]
        mesh.revolve(profile, ColorMesh.plain((1.0, 1.0, 1.0)), segments=segments, shape=lambda point: (point[0] + middle[0], point[1], point[2] + middle[1]), part="cap")

    @staticmethod
    def toadstool() -> ColorMesh:
        """A large and a small mushroom, whose caps lie side by side on one picture."""
        dots = ((0.0, 1, 0.26), (0.88, 5, 0.24))
        colors = ((0.64, 0.42, 0.92), (0.36, 0.60, 0.95))
        caps = [PaintedMesh.cap(color, ColorMesh.blend(color, WriteProps.NAVY, 0.45), WriteProps.CREAM, WriteProps.WHITE, dots) for color in colors]
        stools = ((0.0, 0.0, 1.0, 12), (0.50, 0.26, 0.60, 9))

        def place(position: tuple, normal: tuple) -> tuple:
            index = min(range(2), key=lambda stool: math.hypot(position[0] - stools[stool][0], position[2] - stools[stool][1]) / stools[stool][2])
            x, z, scale, _ = stools[index]
            across, down = PaintedMesh.on_cap((position[0] - x, position[1], position[2] - z), normal, 0.42 * scale, 0.35 * scale, 0.28 * scale)
            return (index + across) / 2, down

        mesh = PaintedMesh("cap", PaintedMesh.beside(*caps), place)
        for x, z, scale, segments in stools:
            LowPoly.post(mesh, (x, -0.05, z), (x, 0.46 * scale, z), (0.12 * scale, 0.08 * scale), WriteProps.CREAM)
            WriteProps.cap(mesh, 0.42 * scale, 0.35 * scale, 0.28 * scale, segments, (x, z))
        return mesh

    @staticmethod
    def crystal() -> ColorMesh:
        mesh = ColorMesh()
        for angle, lean, height, radius in ((0.0, 0.0, 1.35, 0.24), (0.8, 0.34, 0.90, 0.17), (2.9, 0.38, 0.75, 0.16), (4.6, 0.30, 1.0, 0.18)):
            foot = (0.16 * math.cos(angle) * (lean > 0), -0.1, 0.16 * math.sin(angle) * (lean > 0))
            tip = (foot[0] + lean * height * math.cos(angle), height, foot[2] + lean * height * math.sin(angle))
            shoulder = tuple(a + (b - a) * 0.74 for a, b in zip(foot, tip, strict=True))
            frame = ColorMesh.frame(foot, tip)
            low, high = LowPoly.circle(foot, frame, radius * 0.8, 6), LowPoly.circle(shoulder, frame, radius, 6)
            for side in range(6):
                following = (side + 1) % 6
                shape = MeshShape.empty()
                MeshShape.polygon(shape, [low[side], low[following], high[following], high[side]])
                MeshShape.polygon(shape, [high[side], high[following], tip])
                mesh.add(shape, lambda position, _normal: ColorMesh.blend((0.36, 0.62, 0.95), (0.80, 0.95, 1.0), ColorMesh.smooth(0.0, 1.0, position[1])), part="gloss")
        return mesh

    @staticmethod
    def lantern() -> ColorMesh:
        mesh = ColorMesh()
        LowPoly.post(mesh, (0.0, -0.1, 0.0), (0.0, 1.38, 0.0), (0.10, 0.055), WriteProps.WOOD_DARK)
        LowPoly.block(mesh, (0.30, 0.06, 0.30), (0.0, 1.36, 0.0), WriteProps.WOOD_DARK, bottom=True)
        mesh.revolve([(1.38, 0.0), (1.38, 0.12), (1.55, 0.17), (1.72, 0.12), (1.72, 0.0)], ColorMesh.plain((1.0, 0.80, 0.42)), segments=6, part="streetlight")
        mesh.revolve([(1.70, 0.0), (1.70, 0.25), (2.0, 0.0)], ColorMesh.plain(WriteProps.TEAL), segments=6)
        return mesh

    # The buildings.

    @staticmethod
    def window(mesh: ColorMesh, place: tuple, size: tuple, turn: float) -> None:
        """Adds a window that looks along negative `z` turned by an angle: a frame, a pane that glows and a cross before it."""
        width, height = size
        sine, cosine = math.sin(turn), math.cos(turn)
        for box, depth, color, part in (
            ((width + 0.12, height + 0.12, 0.06), 0.0, WriteProps.WOOD_DARK, "paint"),
            ((width, height, 0.05), 0.02, WriteProps.GLASS, "window"),
            ((0.05, height, 0.05), 0.035, WriteProps.WOOD_DARK, "paint"),
            ((width, 0.05, 0.05), 0.035, WriteProps.WOOD_DARK, "paint"),
        ):
            LowPoly.block(mesh, box, (place[0] - sine * depth, place[1], place[2] - cosine * depth), color, turn, part=part)

    @staticmethod
    def cottage() -> ColorMesh:
        mesh = ColorMesh()
        LowPoly.block(mesh, (2.5, 0.40, 2.1), (0.0, 0.10, 0.0), WriteProps.STONE)
        LowPoly.block(mesh, (2.3, 1.5, 1.9), (0.0, 0.98, 0.0), WriteProps.CREAM)
        mesh.add(MeshShape.place(MeshShape.prism(2.3, 1.0, 1.9), (0.0, 1.70, 0.0)), ColorMesh.plain(WriteProps.CREAM))
        slope = math.atan2(1.12, 1.25)
        for side in (-1, 1):
            roof = ToyParts.pitch(LowPoly.box((2.8, 0.14, 1.75), True), side * slope)
            mesh.add(MeshShape.place(roof, (0.0, 2.24, side * 0.62)), WriteProps.gradient(WriteProps.CORAL, WriteProps.BRICK, 1.4, 2.8))
        LowPoly.block(mesh, (0.26, 1.0, 0.26), (0.72, 2.72, 0.45), WriteProps.STONE)
        LowPoly.block(mesh, (0.36, 0.12, 0.36), (0.72, 3.22, 0.45), WriteProps.STONE_LIGHT, bottom=True)
        LowPoly.block(mesh, (0.72, 1.10, 0.08), (-0.42, 0.82, -0.95), WriteProps.WOOD_DARK)
        LowPoly.block(mesh, (0.56, 0.98, 0.08), (-0.42, 0.77, -0.98), WriteProps.TEAL)
        LowPoly.block(mesh, (0.07, 0.07, 0.06), (-0.24, 0.78, -1.03), WriteProps.YELLOW)
        for turn, x, z in ((0.0, 0.52, -0.95), (math.pi, 0.0, 0.95), (-math.pi / 2, 1.15, 0.0), (math.pi / 2, -1.15, 0.0)):
            WriteProps.window(mesh, (x, 1.10, z), (0.46, 0.50), turn)
        return mesh

    @staticmethod
    def windmill() -> tuple:
        mesh = ColorMesh()
        mesh.revolve(
            [(-0.1, 0.0), (-0.1, 1.45), (0.32, 1.38), (0.32, 1.22), (3.4, 0.86), (3.4, 0.0)], lambda position, _normal: WriteProps.STONE if position[1] < 0.31 else WriteProps.CREAM, segments=12
        )
        mesh.revolve([(3.30, 0.0), (3.30, 1.12), (3.95, 0.74), (4.70, 0.0)], WriteProps.gradient(WriteProps.CORAL, WriteProps.BRICK, 3.1, 4.6), segments=12)
        LowPoly.block(mesh, (0.80, 1.30, 0.30), (0.0, 0.90, -1.12), WriteProps.WOOD_DARK)
        LowPoly.block(mesh, (0.62, 1.15, 0.30), (0.0, 0.85, -1.15), WriteProps.TEAL)
        LowPoly.post(mesh, (0.0, 3.62, -0.5), (0.0, 3.62, -1.35), (0.10, 0.10), WriteProps.WOOD_DARK)

        wheel = ColorMesh()
        LowPoly.lump(wheel, (0.0, 0.0, 0.0), (0.20, 0.20, 0.16), ColorMesh.plain(WriteProps.YELLOW), 3, 6)
        for index in range(4):
            angle = math.tau * index / 4
            spar = MeshShape.place(LowPoly.box((0.09, 2.3, 0.09)), (0.0, 1.15, 0.0))
            cloth = MeshShape.place(LowPoly.box((0.48, 1.66, 0.045), True), (0.26, 1.38, 0.0))
            wheel.add(MeshShape.roll(spar, angle), ColorMesh.plain(WriteProps.WOOD_DARK))
            wheel.add(MeshShape.roll(cloth, angle), ColorMesh.plain(WriteProps.CREAM if index % 2 else WriteProps.CORAL))
        return mesh, ("wheel", (0.0, 3.62, -1.40), wheel)

    # The sky.

    @staticmethod
    def cloud() -> ColorMesh:
        mesh = ColorMesh()
        white = ColorMesh.plain((1.0, 1.0, 1.0))
        masses = (
            ((0.0, 0.40, 0.0), (1.35, 1.02, 1.08), 2),
            ((1.25, 0.10, 0.12), (1.05, 0.72, 0.86), 2),
            ((-1.30, 0.12, -0.08), (1.10, 0.76, 0.88), 2),
        )
        LowPoly.clump(mesh, masses, white, (0.86, 0.90, 0.98))
        return mesh

    @staticmethod
    def balloon() -> ColorMesh:
        mesh = ColorMesh()
        stripes = (WriteProps.CORAL, WriteProps.CREAM, WriteProps.BLUE, WriteProps.CREAM)
        rows = [LowPoly.circle((0.0, height, 0.0), WriteProps.LEVEL, radius, 16) for height, radius in ((1.7, 0.36), (2.9, 1.24), (4.1, 1.82), (5.2, 1.78), (6.1, 1.16), (6.55, 0.01))]
        for side in range(16):
            following = (side + 1) % 16
            for low, high in itertools.pairwise(rows):
                WriteProps.gore(mesh, (low[side], low[following], high[following], high[side]), stripes[side // 2 % 4])
        LowPoly.block(mesh, (0.86, 0.70, 0.86), (0.0, 0.35, 0.0), WriteProps.WOOD, bottom=True)
        LowPoly.block(mesh, (0.98, 0.10, 0.98), (0.0, 0.70, 0.0), WriteProps.WOOD_DARK, bottom=True)
        for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            LowPoly.post(mesh, (0.40 * x, 0.68, 0.40 * z), (0.26 * x, 1.85, 0.26 * z), (0.025, 0.025), WriteProps.WOOD_DARK, 3)
        return mesh

    @staticmethod
    def gore(mesh: ColorMesh, corners: tuple, color: tuple) -> None:
        """Adds a piece of the hull of the balloon, whose normals run on from piece to piece."""
        lists = mesh.lists("paint")
        first = len(lists["positions"])
        for corner in corners:
            mesh.vertex(lists, corner, VectorMath.normalize((corner[0], (corner[1] - 4.3) * 0.75, corner[2])), lambda _position, _normal: color)
        LowPoly.face(lists, (first, first + 1, first + 2))
        LowPoly.face(lists, (first, first + 2, first + 3))

    # What the marble meets.

    @staticmethod
    def star(outer: float, inner: float, height: float, depth: float) -> list:
        sizes = [outer if step % 2 == 0 else inner for step in range(10)]
        return [(size * math.sin(math.pi * step / 5), height + size * math.cos(math.pi * step / 5), depth) for step, size in enumerate(sizes)]

    @staticmethod
    def coin() -> ColorMesh:
        """A thick coin that stands upright, whose edge shades as a round one, with a star on both of its sides."""
        radius, sides = 0.345, 16

        def place(position: tuple, normal: tuple) -> tuple:
            return (0.5 + 0.5 * position[0] / radius, 0.5 - 0.5 * position[1] / radius) if abs(normal[2]) > 0.8 else (0.02, 0.02)

        mesh = PaintedMesh("coin", PaintedMesh.coin(WriteProps.GOLD, WriteProps.AMBER, (1.0, 0.90, 0.46)), place)
        axes = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0))
        white = (1.0, 1.0, 1.0)
        rims = [LowPoly.circle((0.0, 0.0, side * 0.06), axes, radius, sides) for side in (-1, 1)]
        for side, rim in zip((-1, 1), rims, strict=True):
            LowPoly.disc(mesh, rim, (0.0, 0.0, float(side)), white, 0.35, "coin")

        lists = mesh.lists("coin")
        first = len(lists["positions"])
        for side, rim in zip((-1, 1), rims, strict=True):
            for point in rim:
                mesh.vertex(lists, point, VectorMath.normalize((point[0], point[1], side * 0.14)), lambda _position, _normal: white)
        for step in range(sides):
            following = (step + 1) % sides
            LowPoly.face(lists, (first + step, first + following, first + sides + following))
            LowPoly.face(lists, (first + step, first + sides + following, first + sides + step))
        return mesh

    @staticmethod
    def bumper() -> tuple:
        mesh = ColorMesh()
        LowPoly.post(mesh, (0.0, -0.15, 0.0), (0.0, 0.62, 0.0), (0.50, 0.34), WriteProps.CREAM, 10)
        picture = PaintedMesh.cap(WriteProps.RED, (0.62, 0.10, 0.18), WriteProps.CREAM, WriteProps.WHITE, ((0.0, 1, 0.26), (0.92, 6, 0.21)))
        cap = PaintedMesh("cap", picture, lambda position, normal: PaintedMesh.on_cap(position, normal, 0.0, 0.95, 0.72))
        WriteProps.cap(cap, 0.0, 0.95, 0.72, 20)
        return mesh, ("cap", (0.0, 0.56, 0.0), cap)

    @staticmethod
    def fan() -> tuple:
        """A pinwheel on a post with a hood behind its wheel."""
        mesh = ColorMesh()
        LowPoly.post(mesh, (0.0, -0.3, 0.35), (0.0, 0.95, 0.35), (0.30, 0.14), WriteProps.WOOD_DARK, 6)
        mesh.revolve([(-0.34, 0.0), (-0.20, 0.27), (0.30, 0.22), (0.46, 0.0)], ColorMesh.plain(WriteProps.TEAL), segments=8, shape=lambda point: (point[0], point[2] + 0.95, point[1] + 0.3))

        wheel = ColorMesh()
        LowPoly.lump(wheel, (0.0, 0.0, -0.05), (0.17, 0.17, 0.14), ColorMesh.plain(WriteProps.YELLOW), 3, 6)
        colors = (WriteProps.CORAL, WriteProps.CREAM, WriteProps.BLUE, WriteProps.CREAM, WriteProps.YELLOW, WriteProps.CREAM)
        for index in range(6):
            corners = [WriteProps.blade(math.tau * index / 6, along, side) for along, side in ((0.12, -0.10), (0.12, 0.10), (0.70, 0.30), (1.05, 0.16), (1.05, -0.10), (0.62, -0.26))]
            blade = MeshShape.empty()
            MeshShape.polygon(blade, corners)
            MeshShape.polygon(blade, corners[::-1])
            wheel.add(blade, ColorMesh.plain(colors[index]))
        return mesh, ("wheel", (0.0, 0.95, -0.12), wheel)

    @staticmethod
    def blade(turn: float, along: float, side: float) -> tuple:
        """Returns a corner of a blade, which stands at a slant in the wind."""
        x, z = side * math.cos(0.6), side * math.sin(0.6)
        return (x * math.cos(turn) - along * math.sin(turn), x * math.sin(turn) + along * math.cos(turn), z)

    @staticmethod
    def deck() -> ColorMesh:
        """A raft of planks of one meter on a side, which the game stretches to the size of the deck, with a rim that tells where it ends."""
        mesh = ColorMesh()
        for index in range(5):
            color = (WriteProps.WOOD, (0.86, 0.63, 0.40), (0.74, 0.50, 0.30))[index % 3]
            LowPoly.block(mesh, (0.92, 0.05, 0.176), (0.0, -0.025, -0.372 + 0.186 * index), color, bottom=True)
        for side in (-1, 1):
            LowPoly.block(mesh, (0.06, 0.085, 1.0), (side * 0.47, -0.0375, 0.0), WriteProps.BLUE, bottom=True)
            LowPoly.block(mesh, (0.98, 0.085, 0.06), (0.0, -0.0375, side * 0.47), WriteProps.BLUE, bottom=True)
        return mesh

    @staticmethod
    def checkpoint() -> tuple:
        """Two posts beside the path, with the flag that rises on the right one."""
        mesh = ColorMesh()
        for side in (-1, 1):
            LowPoly.post(mesh, (side * 1.75, -0.1, 0.0), (side * 1.75, 0.20, 0.0), (0.27, 0.16), WriteProps.STONE, 6)
            LowPoly.post(mesh, (side * 1.75, 0.18, 0.0), (side * 1.75, 2.7, 0.0), (0.09, 0.065), WriteProps.WOOD_DARK)
            LowPoly.lump(mesh, (side * 1.75, 2.78, 0.0), (0.14, 0.14, 0.14), ColorMesh.plain(WriteProps.YELLOW), 3, 6)

        cloth = MeshShape.empty()
        for near, far in ((0.0, 0.55), (0.55, 1.25)):
            strip = [(-along, height * (0.36 - 0.27 * along), 0.12 * math.sin(along * 5.0) * along) for along, height in ((near, -1), (near, 1), (far, 1), (far, -1))]
            MeshShape.polygon(cloth, strip)
            MeshShape.polygon(cloth, strip[::-1])
        flag = ColorMesh()
        flag.add(cloth, ColorMesh.plain((1.0, 1.0, 1.0)), part="banner")
        return mesh, ("flag", (1.68, 0.55, 0.0), flag)

    @staticmethod
    def gate() -> ColorMesh:
        """The arch at the end of a course: stones in a half circle on two posts and a golden star on the top."""
        mesh = ColorMesh()
        for side in (-1, 1):
            for level in range(4):
                size = 0.66 if level == 0 else 0.52
                LowPoly.block(mesh, (size, 0.42, size), (side * 1.85, 0.20 + 0.45 * level, 0.0), WriteProps.STONE if level % 2 else WriteProps.STONE_LIGHT)
        for index in range(11):
            angle = math.pi * index / 10
            wedge = MeshShape.roll(LowPoly.box((0.50, 0.54, 0.50), True), angle)
            color = WriteProps.BLUE if index == 5 else (WriteProps.STONE if index % 2 else WriteProps.STONE_LIGHT)
            mesh.add(MeshShape.place(wedge, (1.85 * math.cos(angle), 1.85 + 1.85 * math.sin(angle), 0.0)), ColorMesh.plain(color))
        for side in (-1, 1):
            LowPoly.fan(mesh, (0.0, 4.45, side * 0.17), WriteProps.star(0.55, 0.25, 4.45, 0.0), (0.0, 0.0, float(side)), WriteProps.GOLD, "coin")
        return mesh

    @staticmethod
    def pad() -> ColorMesh:
        """A disc of stone that lies in the path, with a ring in the color of the interface."""
        mesh = ColorMesh()
        pale = (0.90, 0.89, 0.95)
        LowPoly.fan(mesh, (0.0, 0.03, 0.0), LowPoly.circle((0.0, 0.03, 0.0), WriteProps.LEVEL, 1.0, 24), WriteProps.UP, pale)
        lists = mesh.lists("paint")
        for near, far, low, color in ((1.0, 1.22, 0.03, WriteProps.BLUE), (1.22, 1.42, 0.0, pale)):
            first = len(lists["positions"])
            for point in (*LowPoly.circle((0.0, 0.03, 0.0), WriteProps.LEVEL, near, 24), *LowPoly.circle((0.0, low, 0.0), WriteProps.LEVEL, far, 24)):
                mesh.vertex(lists, point, WriteProps.UP, lambda _position, _normal, color=color: color)
            for step in range(24):
                following = (step + 1) % 24
                LowPoly.face(lists, (first + step, first + following, first + 24 + following))
                LowPoly.face(lists, (first + step, first + 24 + following, first + 24 + step))
        return mesh

    @staticmethod
    def write(name: str, folder: str, budget: int) -> None:
        model = getattr(WriteProps, name)()
        mesh, children = (model[0], model[1:]) if isinstance(model, tuple) else (model, ())
        count = LowPoly.count(mesh, *(child[2] for child in children))
        if count > budget:
            sys.exit(f'The model "{name}" has {count} triangles, and its budget is {budget}. Build it with fewer.')

        target = WriteProps.FOLDER / folder / f"{name}.glb"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(mesh.glb(name, children))
        print(f"{name}: {count} of {budget} triangles")

    @staticmethod
    def main() -> None:
        ColorMesh.MATERIALS |= {"coin": {"roughness": 0.24, "emissive": "#FFA818", "strength": 0.22}, "cap": {"roughness": 0.34}, "banner": {"roughness": 0.80}}
        for name, budget in WriteProps.STILL.items():
            WriteProps.write(name, "still", budget)
        for name, budget in WriteProps.MOVING.items():
            WriteProps.write(name, "moving", budget)


if __name__ == "__main__":
    WriteProps.main()
