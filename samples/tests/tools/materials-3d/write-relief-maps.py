"""Works out the maps of the relief test of the 3D materials: the colors and the heights of a floor of cobbles, the heights of a carved rosette, and the color and the normals of the grain of leather.

Run it from the repository with `uv run samples/tests/tools/materials-3d/write-relief-maps.py`. The cobbles and the grain repeat without a seam, and the edges of the rosette lie at the level of the wall around it.
"""

from pathlib import Path

import numpy

from haylen_art.png_image import Image


class ReliefMaps:
    """The maps as arrays of rows from the top down, each value from 0 to 1."""

    FOLDER = Path(__file__).resolve().parents[2] / "content" / "materials-3d"
    SEED = 7

    COBBLE_SIDE = 512
    COBBLES = 5
    STONE_COLORS = ((0.66, 0.61, 0.54), (0.58, 0.55, 0.52), (0.72, 0.66, 0.56), (0.55, 0.50, 0.46), (0.63, 0.60, 0.58))
    MORTAR_COLOR = (0.36, 0.31, 0.27)

    ROSETTE_SIDE = 512
    # The level of the wall around the rosette, which cuts below it and rises above it.
    WALL_LEVEL = 0.35

    GRAIN_SIDE = 256
    GRAINS = 14
    GRAIN_SLOPE = 3.0

    @staticmethod
    def smooth(value: numpy.ndarray, start: float, end: float) -> numpy.ndarray:
        share = numpy.clip((value - start) / (end - start), 0, 1)
        return share * share * (3 - 2 * share)

    @staticmethod
    def cells(side: int, count: int, jitter: float, sharpness: float) -> tuple[numpy.ndarray, numpy.ndarray]:
        """The stones of a grid of points moved from the middle of their squares, which repeats: how far each pixel lies from the nearest edge of its stone, in squares, with corners that round as `sharpness` falls, and the index of its stone."""
        random = numpy.random.default_rng(ReliefMaps.SEED)
        middles = 0.5 + (random.random((count, count, 2)) - 0.5) * jitter
        axis = (numpy.arange(side) + 0.5) / side * count
        columns, rows = numpy.meshgrid(axis, axis)
        points = numpy.stack((columns, rows), axis=2)
        square = numpy.floor(points).astype(int)
        neighbors = []
        owners = []
        for down in range(-2, 3):
            for across in range(-2, 3):
                place = square + numpy.array((across, down))
                wrapped = place % count
                neighbors.append(place + middles[wrapped[..., 1], wrapped[..., 0]])
                owners.append(wrapped[..., 1] * count + wrapped[..., 0])
        stones = numpy.stack(neighbors)
        nearest = numpy.linalg.norm(stones - points, axis=3).argmin(axis=0)
        own = numpy.take_along_axis(stones, nearest[None, ..., None], axis=0)[0]
        total = numpy.zeros((side, side))
        for index, stone in enumerate(stones):
            toward = stone - own
            other = nearest != index
            edge = (((stone + own) / 2 - points) * toward).sum(axis=2) / numpy.where(other, numpy.linalg.norm(toward, axis=2), 1)
            total += numpy.where(other, numpy.exp(-sharpness * edge), 0)
        owner = numpy.take_along_axis(numpy.stack(owners), nearest[None], axis=0)[0]
        return -numpy.log(total) / sharpness, owner

    @staticmethod
    def ripple(side: int, waves: int, count: int, seed: int) -> numpy.ndarray:
        """A soft noise from -1 to 1 of plane waves that repeat."""
        random = numpy.random.default_rng(seed)
        axis = (numpy.arange(side) + 0.5) / side * 2 * numpy.pi
        columns, rows = numpy.meshgrid(axis, axis)
        noise = numpy.zeros((side, side))
        for _ in range(count):
            across, down = random.integers(-waves, waves + 1, 2)
            noise += numpy.sin(across * columns + down * rows + random.random() * 2 * numpy.pi)
        return noise / numpy.abs(noise).max()

    @staticmethod
    def cobbles() -> tuple[numpy.ndarray, numpy.ndarray]:
        """The colors and the heights of the floor: domed stones of several heights over the mortar between them."""
        side = ReliefMaps.COBBLE_SIDE
        edge, stone = ReliefMaps.cells(side, ReliefMaps.COBBLES, 0.55, 14.0)
        random = numpy.random.default_rng(ReliefMaps.SEED + 1)
        count = ReliefMaps.COBBLES**2
        tops = 0.78 + 0.22 * random.random(count)
        shades = 0.92 + 0.16 * random.random(count)
        kinds = random.integers(0, len(ReliefMaps.STONE_COLORS), count)

        dome = numpy.sqrt(ReliefMaps.smooth(edge, 0.02, 0.26))
        wear = ReliefMaps.ripple(side, 24, 60, ReliefMaps.SEED + 2)
        heights = 0.06 + dome * (tops[stone] - 0.06) + wear * 0.02 * dome
        cover = ReliefMaps.smooth(edge, 0.02, 0.06)[..., None]
        paint = numpy.array(ReliefMaps.STONE_COLORS)[kinds[stone]] * (shades[stone] + wear * 0.05)[..., None]
        colors = numpy.array(ReliefMaps.MORTAR_COLOR) * (1 - cover) + paint * cover
        return colors, heights

    @staticmethod
    def petals(radius: numpy.ndarray, angle: numpy.ndarray, turn: float, span: tuple[float, float], width: float) -> numpy.ndarray:
        """How high each point of a ring of eight petals stands, from 0 beside them to 1 on their ridge, with a groove along the middle of each."""
        step = numpy.pi / 4
        across = ((angle + turn) % step - step / 2) * radius
        along = numpy.clip((radius - span[0]) / (span[1] - span[0]), 0, 1)
        half = numpy.maximum(width * numpy.sin(numpy.pi * along**0.8), 1e-4)
        place = numpy.clip(numpy.abs(across) / half, 0, 1)
        body = numpy.sqrt(1 - place**2) * ReliefMaps.smooth(half, 0, width * 0.4)
        return body * (1 - 0.3 * numpy.exp(-((place / 0.12) ** 2)))

    @staticmethod
    def rosette() -> numpy.ndarray:
        """The heights of two rings of petals around a boss, inside a ring of beads and a square frame."""
        axis = (numpy.arange(ReliefMaps.ROSETTE_SIDE) + 0.5) / ReliefMaps.ROSETTE_SIDE * 2 - 1
        columns, rows = numpy.meshgrid(axis, axis)
        radius = numpy.hypot(columns, rows)
        angle = numpy.arctan2(rows, columns)
        square = numpy.maximum(numpy.abs(columns), numpy.abs(rows))

        bed = ReliefMaps.WALL_LEVEL - 0.25
        frame = ReliefMaps.smooth(square, 0.82, 0.85) * (1 - ReliefMaps.smooth(square, 0.92, 0.95))
        sunk = 1 - ReliefMaps.smooth(square, 0.79, 0.82)
        heights = ReliefMaps.WALL_LEVEL + frame * 0.3 - sunk * 0.25

        outer = ReliefMaps.petals(radius, angle, 0, (0.14, 0.62), 0.17)
        inner = ReliefMaps.petals(radius, angle, numpy.pi / 8, (0.08, 0.4), 0.11)
        boss = numpy.sqrt(numpy.clip(1 - (radius / 0.12) ** 2, 0, 1))
        step = 2 * numpy.pi / 36
        bead_across = (angle % step - step / 2) * 0.71
        beads = numpy.sqrt(numpy.clip(1 - (bead_across**2 + (radius - 0.71) ** 2) / 0.045**2, 0, 1))
        for part, top in ((outer, 0.72), (inner, 0.88), (boss, 1.0), (beads, 0.6)):
            heights = numpy.where(part > 0, numpy.maximum(heights, bed + part * (top - bed)), heights)
        return heights

    @staticmethod
    def grain() -> tuple[numpy.ndarray, numpy.ndarray]:
        """The color of the grain of leather around the middle gray that leaves a base color as it is, and its normals."""
        side = ReliefMaps.GRAIN_SIDE
        edge, _ = ReliefMaps.cells(side, ReliefMaps.GRAINS, 0.9, 9.0)
        heights = numpy.sqrt(ReliefMaps.smooth(edge, -0.1, 0.25))
        shade = 0.36 + 0.17 * heights
        across = (numpy.roll(heights, -1, axis=1) - numpy.roll(heights, 1, axis=1)) / 2
        down = (numpy.roll(heights, -1, axis=0) - numpy.roll(heights, 1, axis=0)) / 2
        normals = numpy.stack((-across * ReliefMaps.GRAIN_SLOPE, down * ReliefMaps.GRAIN_SLOPE, numpy.ones_like(heights)), axis=2)
        normals /= numpy.linalg.norm(normals, axis=2, keepdims=True)
        return shade, normals * 0.5 + 0.5

    @staticmethod
    def save(name: str, values: numpy.ndarray) -> None:
        colors = values if values.ndim == 3 else numpy.repeat(values[..., None], 3, axis=2)
        height, width, _ = colors.shape
        pixels = numpy.full((height, width, 4), 255, numpy.uint8)
        pixels[..., :3] = numpy.rint(numpy.clip(colors, 0, 1) * 255)
        Image(width, height, bytearray(pixels.tobytes())).write(ReliefMaps.FOLDER / name)

    @staticmethod
    def main() -> None:
        ReliefMaps.FOLDER.mkdir(parents=True, exist_ok=True)
        colors, heights = ReliefMaps.cobbles()
        ReliefMaps.save("cobbles.png", colors)
        ReliefMaps.save("cobbles-height.png", heights)
        ReliefMaps.save("rosette-height.png", ReliefMaps.rosette())
        shade, normals = ReliefMaps.grain()
        ReliefMaps.save("leather-color.png", shade)
        ReliefMaps.save("leather-normal.png", normals)


if __name__ == "__main__":
    ReliefMaps.main()
