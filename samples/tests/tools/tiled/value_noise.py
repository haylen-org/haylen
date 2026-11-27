"""The smooth value noise of the maps of the Tiled tests."""

import math
import random


class ValueNoise:
    """Smooth value noise from 0 to 1, so the maps look natural and stay the same on every run."""

    def __init__(self, width: int, height: int, scale: float, seed: int) -> None:
        rng = random.Random(seed)
        columns, rows = math.ceil(width / scale) + 2, math.ceil(height / scale) + 2
        self.scale = scale
        self.lattice = [[rng.random() for _ in range(columns)] for _ in range(rows)]

    @staticmethod
    def smooth(t: float) -> float:
        return t * t * (3 - 2 * t)

    def sample(self, x: int, y: int) -> float:
        fx, fy = x / self.scale, y / self.scale
        ix, iy = int(fx), int(fy)
        tx, ty = ValueNoise.smooth(fx - ix), ValueNoise.smooth(fy - iy)
        top = self.lattice[iy][ix] * (1 - tx) + self.lattice[iy][ix + 1] * tx
        bottom = self.lattice[iy + 1][ix] * (1 - tx) + self.lattice[iy + 1][ix + 1] * tx
        return top * (1 - ty) + bottom * ty
