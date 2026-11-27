"""The ground of a map of the Tiled tests, which maps paint lakes, roads and beaches onto."""

import functools
import itertools
import random
from collections.abc import Callable

from map_builder import MapBuilder
from nature import Nature
from tilesets import Tilesets
from transitions import Transitions
from value_noise import ValueNoise


class Ground:
    """The kinds of ground that the corners of the cells of a map hold, from 0 to the width and the height of the map."""

    def __init__(self, width: int, height: int, seed: int) -> None:
        self.width, self.height = width, height
        self.corners: dict[str, set[tuple[int, int]]] = {kind: set() for kind in Nature.ROWS}
        self.wobble = ValueNoise(width + 4, height + 4, 2.5, seed)

    def paint(self, kind: str, inside: Callable[[int, int], bool]) -> Ground:
        for line in range(self.height + 1):
            for column in range(self.width + 1):
                if inside(column, line):
                    self.corners[kind].add((column, line))
        return self

    def in_blob(self, x: float, y: float, rx: float, ry: float, wobble: float, column: int, line: int) -> bool:
        return ((column - x) / rx) ** 2 + ((line - y) / ry) ** 2 < 1 + wobble * (self.wobble.sample(column + 1, line + 1) - 0.5)

    def blob(self, kind: str, x: float, y: float, rx: float, ry: float, wobble: float = 0.3) -> Ground:
        """Paints an ellipse centered on the corner `x`, `y`, whose edge the noise of the ground bends."""
        return self.paint(kind, functools.partial(self.in_blob, x, y, rx, ry, wobble))

    def on_road(self, points: list[tuple[float, float]], half: float, column: int, line: int) -> bool:
        return min(Nature.distance(column, line, a, b) for a, b in itertools.pairwise(points)) < half + 0.6 * (self.wobble.sample(column + 1, line + 1) - 0.5)

    def road(self, kind: str, points: list[tuple[float, float]], half: float) -> Ground:
        """Paints a road through the corners `points`, as wide as twice `half` corners, with a gentle wander."""
        return self.paint(kind, functools.partial(self.on_road, points, half))

    def holds(self, kind: str, column: int, line: int) -> bool:
        return (column, line) in self.corners[kind]

    def held(self, kind: str, column: int, line: int) -> int:
        """Tells whether a corner holds `kind` as the bit of a corner mask."""
        return int(self.holds(kind, column, line))

    def touches(self, column: int, row: int, kinds: tuple[str, ...] = ("water", "sand", "path", "lava")) -> bool:
        """Tells whether any corner of a cell holds one of `kinds`, so the cell is not open grass."""
        return any(self.holds(kind, column + dx, row + dy) for kind in kinds for dx in (0, 1) for dy in (0, 1))

    def cell(self, kind: str, column: int, line: int) -> int:
        """The global tile of a cell in the corner set of `kind`, 0 where no corner of the cell holds it."""
        tile = Transitions.corner(Nature.ROWS[kind], functools.partial(self.held, kind), column, line)
        return 0 if tile is None else Nature.TRANSITIONS_GID + tile

    def cells(self, kind: str) -> Callable[[int, int], int]:
        """The global tile of each cell in the corner set of `kind`, 0 where no corner of the cell holds it."""
        return functools.partial(self.cell, kind)

    def layer(self, builder: MapBuilder, name: str, kind: str, **extra) -> dict:
        """The tile layer of the corner set of `kind`."""
        return builder.tiles(name, self.cells(kind), **extra)

    def meadow_cell(self, rng: random.Random, column: int, row: int) -> int:
        return Nature.gid(Tilesets.FLOWERS if not self.touches(column, row) and rng.random() < 0.12 else Tilesets.GRASS)

    def meadow(self, builder: MapBuilder, seed: int, **extra) -> dict:
        """Grass on every cell, with flowers on a few of the open ones."""
        rng = random.Random(seed)
        return builder.tiles("ground", functools.partial(self.meadow_cell, rng), **extra)

    def open_cells(self, margin: int = 0) -> list[tuple[int, int]]:
        return [(column, row) for row in range(margin, self.height - margin) for column in range(margin, self.width - margin) if not self.touches(column, row)]
