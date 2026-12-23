"""Writes the oak of the test of baked impostors into `content/graphics-3d/oak.glb`, made for the project in the chunky toy style of the samples.

The oak stands 5 meters tall with its base at the origin: a trunk with flared roots, boughs that reach into the crown and lumps of leaves covered with single leaves, all in one mesh whose vertices carry their color. Every run writes the same file. Run it with `uv run python samples/tests/tools/graphics-3d/write-oak.py`, then bake the far tree with `haylen app bake impostors samples/tests --model graphics-3d/oak.glb --views 8 --view-size 96 --hemisphere`.
"""

import math
import random
from pathlib import Path
from typing import ClassVar

from haylen_art.color_mesh import ColorMesh
from haylen_art.vector_math import VectorMath


class OakModel:
    """Builds the mesh of the oak and writes its file."""

    FILE = Path(__file__).resolve().parents[2] / "content" / "graphics-3d" / "oak.glb"
    BARK_LIGHT = (0.60, 0.42, 0.27)
    BARK_DARK = (0.36, 0.23, 0.15)
    LEAF_LIGHT = (0.62, 0.80, 0.28)
    LEAF_MIDDLE = (0.33, 0.62, 0.24)
    LEAF_DARK = (0.12, 0.33, 0.20)
    # The profile of the trunk, pairs of a height and a radius in meters.
    TRUNK = ((0.0, 0.0), (0.0, 0.46), (0.08, 0.42), (0.22, 0.32), (0.5, 0.25), (0.9, 0.22), (1.4, 0.21), (1.9, 0.23), (2.3, 0.2), (2.6, 0.12), (2.7, 0.0))
    ROOTS = 5
    # The points of the boughs, each from the trunk out into a lump of leaves.
    BOUGHS = (
        ((0.0, 1.55, 0.0), (0.5, 2.0, 0.15), (1.05, 2.55, 0.3)),
        ((0.0, 1.75, 0.0), (-0.5, 2.2, 0.2), (-1.0, 2.7, 0.35)),
        ((0.0, 1.9, 0.0), (0.1, 2.3, -0.5), (0.2, 2.8, -1.0)),
        ((0.0, 2.0, 0.0), (-0.1, 2.5, 0.45), (-0.15, 3.0, 0.9)),
    )
    # The lumps of the crown, each its middle and its radius in meters.
    LUMPS = (
        ((0.0, 3.35, 0.0), 1.15),
        ((1.15, 2.85, 0.35), 0.82),
        ((-1.15, 2.95, 0.4), 0.8),
        ((0.25, 3.0, -1.1), 0.85),
        ((-0.15, 3.05, 1.1), 0.8),
        ((0.8, 3.75, 0.55), 0.72),
        ((-0.75, 3.85, 0.35), 0.74),
        ((-0.65, 3.55, -0.75), 0.76),
        ((0.8, 3.6, -0.65), 0.74),
        ((0.05, 4.3, 0.0), 0.7),
    )
    LEAVES_PER_SQUARE_METER = 26
    LEAF_LENGTH = 0.24
    # The corners of a leaf along its length, across it and out of the lump, as shares of its length, and its triangles.
    LEAF_CORNERS = ((0.0, 0.0, 0.0), (0.4, 0.28, 0.02), (1.0, 0.0, 0.1), (0.4, -0.28, 0.02), (0.45, 0.0, 0.16), (0.45, 0.0, -0.05))
    LEAF_TRIANGLES: ClassVar[tuple] = ((0, 3, 4), (3, 2, 4), (2, 1, 4), (1, 0, 4), (3, 0, 5), (2, 3, 5), (1, 2, 5), (0, 1, 5))

    @staticmethod
    def main() -> None:
        mesh = ColorMesh()
        mesh.revolve(OakModel.TRUNK, OakModel.bark, segments=20, shape=OakModel.root)
        for points in OakModel.BOUGHS:
            mesh.tube(list(points), [0.16, 0.12, 0.06], OakModel.bark, 8)
        generator = random.Random(11)
        for index, (center, radius) in enumerate(OakModel.LUMPS):
            mesh.surface(8, 12, lambda u, v, middle=center, size=radius, seed=index: OakModel.lump(middle, size, seed, u, v), OakModel.shade)
            OakModel.cover(mesh, generator, index)
        OakModel.FILE.parent.mkdir(parents=True, exist_ok=True)
        OakModel.FILE.write_bytes(mesh.glb("Oak"))

    @staticmethod
    def root(position: tuple) -> tuple:
        """Pushes the foot of the trunk out into roots, which fade as the trunk rises."""
        x, height, z = position
        share = max(0.0, 1.0 - height / 0.5) ** 2
        angle = math.atan2(x, z)
        swell = 1.0 + share * 0.35 * math.cos(angle * OakModel.ROOTS) + 0.05 * math.sin(angle * 3.0 + height * 2.0)
        return (x * swell, height, z * swell)

    @staticmethod
    def bark(position: tuple, normal: tuple) -> tuple:
        """The color of the bark, light on the side of the sky and dark at the foot and under the crown."""
        grain = 0.5 + 0.5 * math.sin(math.atan2(position[0], position[2]) * 7.0 + position[1] * 3.0)
        share = ColorMesh.smooth(0.0, 0.7, position[1]) * (1.0 - ColorMesh.smooth(1.5, 2.6, position[1]))
        return ColorMesh.blend(OakModel.BARK_DARK, OakModel.BARK_LIGHT, share * (0.55 + 0.45 * grain))

    @staticmethod
    def lump(center: tuple, radius: float, seed: int, u: float, v: float) -> tuple:
        """Returns a point of a lump of leaves, a ball a little flatter than round that waves push in and out."""
        x, y, z = ColorMesh.ellipsoid_point((0.0, 0.0, 0.0), (1.0, 1.0, 1.0), u, v)
        wave = math.sin(x * 5.0 + seed) * math.sin(y * 4.0 + seed * 2.0) * math.sin(z * 5.0 + seed * 3.0)
        size = radius * (0.93 + 0.08 * wave)
        return (center[0] + x * size, center[1] + y * size * 0.86, center[2] + z * size)

    @staticmethod
    def shade(position: tuple, normal: tuple) -> tuple:
        """The color between the leaves, the dark green that gives the crown its depth."""
        return ColorMesh.blend(OakModel.LEAF_DARK, OakModel.LEAF_MIDDLE, 0.45 * ColorMesh.smooth(-0.2, 1.0, normal[1]))

    @staticmethod
    def cover(mesh: ColorMesh, generator: random.Random, index: int) -> None:
        """Covers a lump with leaves at even places around it, each tilted out of the lump and turned downward, and leaves out the ones that another lump hides."""
        center, radius = OakModel.LUMPS[index]
        count = round(4.0 * math.pi * radius * radius * OakModel.LEAVES_PER_SQUARE_METER)
        golden = math.pi * (3.0 - math.sqrt(5.0))
        for leaf in range(count):
            u = math.acos(1.0 - 2.0 * (leaf + 0.5) / count) / math.pi
            point = OakModel.lump(center, radius, index, u, leaf * golden / (2.0 * math.pi) % 1.0)
            tone = generator.random()
            twist = generator.uniform(-0.7, 0.7)
            length = OakModel.LEAF_LENGTH * generator.uniform(0.8, 1.25)
            if not OakModel.is_hidden(point, index):
                OakModel.leaf(mesh, center, point, (tone, twist, length))

    @staticmethod
    def is_hidden(point: tuple, index: int) -> bool:
        return any(other != index and math.dist(point, center) < radius * 0.8 for other, (center, radius) in enumerate(OakModel.LUMPS))

    @staticmethod
    def leaf(mesh: ColorMesh, center: tuple, point: tuple, look: tuple) -> None:
        """Adds a leaf that grows from a point of its lump, whose normals follow the lump, so the light rolls over the crown as over one soft body."""
        tone, twist, length = look
        out = VectorMath.normalize(ColorMesh.subtract(point, center))
        side = VectorMath.normalize(VectorMath.cross((0.0, 1.0, 0.0), out))
        down = VectorMath.cross(side, out)
        along = tuple(math.cos(twist) * d + math.sin(twist) * s + 0.3 * o for d, s, o in zip(down, side, out, strict=True))
        along = VectorMath.normalize(along)
        across = VectorMath.normalize(VectorMath.cross(out, along))
        lift = VectorMath.cross(along, across)
        positions, normals = [], []
        for x, y, z in OakModel.LEAF_CORNERS:
            offset = tuple(length * (x * a + y * b + z * c) for a, b, c in zip(along, across, lift, strict=True))
            facing = tuple(o + 0.6 * (y * 3.0 * b + (z * 4.0) * c) for o, b, c in zip(out, across, lift, strict=True))
            positions.append(tuple(p + o for p, o in zip(point, offset, strict=True)))
            normals.append(VectorMath.normalize(facing))
        height = ColorMesh.smooth(2.2, 4.8, point[1]) * 0.55 + ColorMesh.smooth(-0.5, 1.0, out[1]) * 0.45
        base = ColorMesh.blend(OakModel.LEAF_DARK, OakModel.LEAF_MIDDLE, 0.35 + 0.65 * ColorMesh.smooth(0.0, 0.45, height))
        color = ColorMesh.blend(base, OakModel.LEAF_LIGHT, ColorMesh.smooth(0.3, 1.0, height) * (0.45 + 0.55 * tone))
        indices = [corner for triangle in OakModel.LEAF_TRIANGLES for corner in triangle]
        mesh.add({"positions": positions, "normals": normals, "indices": indices}, ColorMesh.plain(color))


if __name__ == "__main__":
    OakModel.main()
