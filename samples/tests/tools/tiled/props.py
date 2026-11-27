"""The props that stand on the cells of the maps of the Tiled tests."""

import random
from typing import ClassVar

from map_builder import MapBuilder
from nature import Nature
from tilesets import Tilesets


class Props:
    """Tile objects that stand on the cells of a map: the trees and the lamp of the props tileset, the bushes, rocks and items of the terrain tileset and the props of the scenery tileset, at sizes in the units of the grid."""

    # The size of each kind of prop, and the tileset tile and alignment it draws with: props and scenery stand on the middle of their bottom edge, terrain tiles on their bottom-left corner.
    KINDS: ClassVar[dict[str, tuple[int, int, int, str]]] = {
        "tree": (Nature.PROPS_GID + Tilesets.TREE, 64, 128, "middle"),
        "pine": (Nature.PROPS_GID + Tilesets.PINE, 56, 112, "middle"),
        "lamp": (Nature.PROPS_GID + Tilesets.LAMP, 40, 80, "middle"),
        "bush": (Nature.gid(Tilesets.BUSH), 44, 44, "left"),
        "rock": (Nature.gid(Tilesets.ROCK), 44, 44, "left"),
        "crate": (Nature.gid(Tilesets.CRATE), 40, 40, "left"),
        "chest": (Nature.gid(Tilesets.CHEST), 44, 44, "left"),
        "sign": (Nature.gid(Tilesets.SIGN), 48, 48, "left"),
        "flag": (Nature.gid(Tilesets.FLAG), 44, 44, "left"),
        "coin": (Nature.gid(Tilesets.COIN), 36, 36, "left"),
        "slime": (Nature.gid(Tilesets.SLIME), 48, 48, "left"),
        "stump": (Nature.SCENERY_GID + Tilesets.STUMP, 64, 46, "middle"),
        "log": (Nature.SCENERY_GID + Tilesets.LOG, 72, 47, "middle"),
        "blossoms": (Nature.SCENERY_GID + Tilesets.BLOSSOMS, 54, 50, "middle"),
        "mushrooms": (Nature.SCENERY_GID + Tilesets.MUSHROOMS, 46, 40, "middle"),
        "reeds": (Nature.SCENERY_GID + Tilesets.REEDS, 44, 50, "middle"),
        "barrel": (Nature.SCENERY_GID + Tilesets.BARREL, 34, 42, "middle"),
        "signpost": (Nature.SCENERY_GID + Tilesets.SIGNPOST, 48, 60, "middle"),
        "well": (Nature.SCENERY_GID + Tilesets.WELL, 64, 80, "middle"),
        "campfire": (Nature.SCENERY_GID + Tilesets.CAMPFIRE, 60, 59, "middle"),
    }

    def __init__(self, builder: MapBuilder, tile: int = 32) -> None:
        self.builder, self.tile = builder, tile
        self.objects: list[dict] = []

    def at(self, kind: str, x: float, y: float, name: str | None = None, scale: float = 1.0, **fields) -> dict:
        """Places a prop with the middle of its bottom edge on the point `x`, `y` in units of the grid."""
        tile, width, height, alignment = Props.KINDS[kind]
        width, height = round(width * scale), round(height * scale)
        left = x if alignment == "middle" else x - width / 2
        placed = self.builder.object(name=name or kind, type=fields.pop("type", kind), gid=tile, x=round(left), y=round(y), width=width, height=height, **fields)
        self.objects.append(placed)
        return placed

    def on(self, kind: str, cell: tuple[int, int], rng: random.Random, name: str | None = None, scale: float = 1.0) -> dict:
        """Places a prop on a cell, a little off its middle so rows of props never look planted."""
        column, row = cell
        return self.at(kind, (column + 0.5 + rng.uniform(-0.2, 0.2)) * self.tile, (row + 0.85 + rng.uniform(-0.1, 0.1)) * self.tile, name, scale)
