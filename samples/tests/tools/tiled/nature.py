"""The landscape of the maps of the Tiled tests: water, lava, sand, paths and grass held by the corners of the cells, which the corner sets of the transitions blend into each other, and the props that stand on the open ground.

A map paints shapes onto a `Ground`, lakes as blobs and roads as lines, and the ground gives back the tile layers of the corner sets and tells which cells are open, so trees, bushes and rocks never stand in the water or on a road. The `Props` of a map stand on those open cells.
"""

import math
import random
from typing import ClassVar

from tilesets import Tilesets
from transitions import Transitions


class Nature:
    """The tilesets that the maps of the landscape list, the first global ids of their tiles, and the helpers that place things on the ground."""

    TERRAIN = "../tilesets/terrain.tsj"
    PROPS = "../tilesets/props.tsj"
    TRANSITIONS = "../tilesets/transitions.tsj"
    SCENERY = "../tilesets/scenery.tsj"
    ROOFS = "../tilesets/roofs.tsj"
    PROPS_GID = 33
    TRANSITIONS_GID = 41
    SCENERY_GID = TRANSITIONS_GID + Transitions.COLUMNS * (Transitions.GRASS + 1)
    ROOFS_GID = SCENERY_GID + len(Tilesets.SCENERY)

    # The rows of the corner sets of each kind of ground.
    ROWS: ClassVar[dict[str, int]] = {"water": Transitions.WATER, "sand": Transitions.SAND, "path": Transitions.PATH, "lava": Transitions.LAVA, "grass": Transitions.GRASS}

    @staticmethod
    def gid(tile: int) -> int:
        """The global id of a tile of the terrain tileset, which every map lists first."""
        return tile + 1

    @staticmethod
    def distance(x: float, y: float, a: tuple[float, float], b: tuple[float, float]) -> float:
        """The distance from a point to the segment from `a` to `b`."""
        dx, dy = b[0] - a[0], b[1] - a[1]
        share = 0.0 if dx == dy == 0 else max(0.0, min(1.0, ((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy)))
        return math.hypot(x - a[0] - share * dx, y - a[1] - share * dy)

    @staticmethod
    def scatter(cells: list[tuple[int, int]], count: int, spacing: float, seed: int, taken: list[tuple[float, float]] | None = None) -> list[tuple[int, int]]:
        """Picks up to `count` of `cells` at random, each at least `spacing` cells from the others and from `taken`."""
        rng = random.Random(seed)
        pool = list(cells)
        rng.shuffle(pool)
        picked: list[tuple[int, int]] = []
        others = list(taken or [])
        for cell in pool:
            if len(picked) == count:
                break
            if all(math.hypot(cell[0] - x, cell[1] - y) >= spacing for x, y in others):
                picked.append(cell)
                others.append(cell)
        return picked
