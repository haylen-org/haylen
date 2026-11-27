"""The transitions of the Tiled tests: water with its sandy shore, sand and dirt paths that blend into the grass, lava in a crust of scorched rock, and grass that ends in a ragged edge over the sand, as corner sets of sixteen tiles.

Every tile of a set is drawn from the painted textures of `tiles/terrain.png` and the four corners it covers: the corners that hold the terrain pull its edge toward them, and a noise that repeats every tile makes the edge wander naturally. The edge along a side of a tile depends only on the two corners of that side and the noise repeats across tiles, so any two tiles that share corners join without a seam. The water and the lava tiles play the four frames of their textures, and the sets are Tiled corner sets, so maps pick their tiles from the terrain at the corners of their cells. The sets keep their rows, so the lava follows the paths.
"""

import functools
import random
from pathlib import Path

from tiled_json import TiledJson
from tilesets import Tilesets

from haylen_art.png_image import Image


class Transitions:
    """The corner sets of the Tiled tests: the image of their tiles, their tileset and the tile of each cell of a map."""

    TILES = Path(__file__).resolve().parents[2] / "content" / "tiled" / "tiles"
    SIZE = 32 * Tilesets.SCALE
    COLUMNS = 16
    # The sets and the row of their first tiles: the water and the lava take a row for each frame of their animation.
    WATER, SAND, PATH, LAVA, GRASS = 0, 4, 5, 6, 10
    FRAMES = 4

    class Field:
        """The terrain of a tile: one where its corners hold it, zero where they do not, with a noise that repeats every tile."""

        def __init__(self, seed: int) -> None:
            rng = random.Random(seed)
            self.octaves = [(cells, weight, [[rng.uniform(-1, 1) for _ in range(cells)] for _ in range(cells)]) for cells, weight in ((4, 0.7), (8, 0.3))]

        def noise(self, x: float, y: float) -> float:
            total = 0.0
            for cells, weight, values in self.octaves:
                u, v = x * cells, y * cells
                column, row = int(u) % cells, int(v) % cells
                fx, fy = u - int(u), v - int(v)
                fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
                top = values[row][column] * (1 - fx) + values[row][(column + 1) % cells] * fx
                bottom = values[(row + 1) % cells][column] * (1 - fx) + values[(row + 1) % cells][(column + 1) % cells] * fx
                total += weight * (top * (1 - fy) + bottom * fy)
            return total

        def value(self, mask: int, x: float, y: float) -> float:
            """Returns how far a point lies inside the terrain, positive inside and negative outside, for the corners of `mask`: 1 the top left, 2 the top right, 4 the bottom right and 8 the bottom left."""
            corners = [(mask >> bit) & 1 for bit in range(4)]
            top = corners[0] * (1 - x) + corners[1] * x
            bottom = corners[3] * (1 - x) + corners[2] * x
            return top * (1 - y) + bottom * y - 0.5 + 0.12 * self.noise(x, y)

    @staticmethod
    def texture(atlas: Image, tile: int) -> Image:
        return atlas.crop(Tilesets.MARGIN + tile % 8 * (Transitions.SIZE + Tilesets.SPACING), Tilesets.MARGIN + tile // 8 * (Transitions.SIZE + Tilesets.SPACING), Transitions.SIZE, Transitions.SIZE)

    @staticmethod
    def ramp(value: float, edge: float, width: float = 0.012) -> float:
        """Rises from zero to one across the edge, so every border fades over about one and a half pixels."""
        share = min(1.0, max(0.0, (value - edge) / width + 0.5))
        return share * share * (3 - 2 * share)

    @staticmethod
    def mix(first: tuple, second: tuple, share: float) -> tuple:
        return tuple(a * (1 - share) + b * share for a, b in zip(first, second, strict=True))

    @staticmethod
    def draw(mask: int, field: Transitions.Field, layers) -> Image:
        """Draws the tile of a corner mask from its layers, each a function of the depth inside the terrain and the pixel that returns a color with its alpha, laid from the bottom up."""
        size = Transitions.SIZE
        tile = Image.blank(size, size)
        for y in range(size):
            for x in range(size):
                depth = field.value(mask, (x + 0.5) / size, (y + 0.5) / size)
                color, alpha = (0.0, 0.0, 0.0), 0.0
                for layer in layers:
                    over, cover = layer(depth, x, y)
                    if cover <= 0:
                        continue
                    total = cover + alpha * (1 - cover)
                    color = tuple((o * cover + c * alpha * (1 - cover)) / total for o, c in zip(over, color, strict=True))
                    alpha = total
                tile.pixels[(y * size + x) * 4 : (y * size + x) * 4 + 4] = bytes((*(round(value) for value in color), round(alpha * 255)))
        return tile

    @staticmethod
    def pixel(image: Image, x: int, y: int) -> tuple:
        return tuple(image.pixels[(y * Transitions.SIZE + x) * 4 : (y * Transitions.SIZE + x) * 4 + 3])

    @staticmethod
    def shore(sand: Image, depth: float, x: int, y: int) -> tuple:
        wet = Transitions.ramp(depth, 0.03, 0.03)
        return Transitions.mix(Transitions.pixel(sand, x, y), (176, 140, 92), wet * 0.45), Transitions.ramp(depth, -0.07)

    @staticmethod
    def lake(water: Image, depth: float, x: int, y: int) -> tuple:
        return Transitions.pixel(water, x, y), Transitions.ramp(depth, 0.06)

    @staticmethod
    def foam(depth: float, x: int, y: int) -> tuple:
        return (240, 250, 255), 0.75 * Transitions.ramp(depth, 0.06) * (1 - Transitions.ramp(depth, 0.095))

    @staticmethod
    def water_layers(sand: Image, water: Image) -> tuple:
        return functools.partial(Transitions.shore, sand), functools.partial(Transitions.lake, water), Transitions.foam

    @staticmethod
    def rock(crust: Image, depth: float, x: int, y: int) -> tuple:
        return Transitions.mix(Transitions.pixel(crust, x, y), (58, 34, 28), 0.55 + 0.25 * Transitions.ramp(depth, 0.02, 0.04)), Transitions.ramp(depth, -0.06)

    @staticmethod
    def melt(lava: Image, depth: float, x: int, y: int) -> tuple:
        return Transitions.pixel(lava, x, y), Transitions.ramp(depth, 0.07)

    @staticmethod
    def seam(depth: float, x: int, y: int) -> tuple:
        return (255, 214, 120), 0.8 * Transitions.ramp(depth, 0.07) * (1 - Transitions.ramp(depth, 0.1))

    @staticmethod
    def lava_layers(crust: Image, lava: Image) -> tuple:
        """The lava sits in a crust of scorched rock, with a glowing seam where it meets the crust."""
        return functools.partial(Transitions.rock, crust), functools.partial(Transitions.melt, lava), Transitions.seam

    @staticmethod
    def ground(surface: Image, rim: tuple, depth: float, x: int, y: int) -> tuple:
        return Transitions.mix(Transitions.pixel(surface, x, y), rim, 0.35 * (1 - Transitions.ramp(depth, 0.03, 0.03))), Transitions.ramp(depth, 0.0)

    @staticmethod
    def solid_layers(surface: Image, rim: tuple) -> tuple:
        return (functools.partial(Transitions.ground, surface, rim),)

    @staticmethod
    def extruded(tile: Image) -> Image:
        """Grows a tile by its gutter of its own edge pixels, so the linear filter never reads a neighbour."""
        size, margin = Transitions.SIZE, Tilesets.MARGIN
        grown = Image.blank(size + 2 * margin, size + 2 * margin)
        for y in range(grown.height):
            for x in range(grown.width):
                source = (min(size - 1, max(0, y - margin)) * size + min(size - 1, max(0, x - margin))) * 4
                grown.pixels[(y * grown.width + x) * 4 : (y * grown.width + x) * 4 + 4] = tile.pixels[source : source + 4]
        return grown

    @staticmethod
    def write_image() -> None:
        atlas = Image.read(Transitions.TILES / "terrain.png")
        sand, dirt = Transitions.texture(atlas, Tilesets.SAND), Transitions.texture(atlas, Tilesets.DIRT)
        rows = {}
        for frame in range(Transitions.FRAMES):
            rows[Transitions.WATER + frame] = (Transitions.water_layers(sand, Transitions.texture(atlas, Tilesets.WATER + frame)), 31)
        rows[Transitions.SAND] = (Transitions.solid_layers(sand, (196, 150, 84)), 47)
        rows[Transitions.PATH] = (Transitions.solid_layers(dirt, (92, 52, 28)), 59)
        for frame in range(Transitions.FRAMES):
            rows[Transitions.LAVA + frame] = (Transitions.lava_layers(dirt, Transitions.texture(atlas, Tilesets.LAVA + frame)), 71)
        rows[Transitions.GRASS] = (Transitions.solid_layers(Transitions.texture(atlas, Tilesets.GRASS), (64, 128, 40)), 83)
        width, height = Tilesets.atlas_size(Transitions.COLUMNS, len(rows), Transitions.SIZE, Transitions.SIZE)
        image = Image.blank(width, height)
        for row, (layers, seed) in rows.items():
            field = Transitions.Field(seed)
            for mask in range(1, 16):
                image.paste(Transitions.extruded(Transitions.draw(mask, field, layers)), mask * (Transitions.SIZE + Tilesets.SPACING), row * (Transitions.SIZE + Tilesets.SPACING))
        image.write(Transitions.TILES / "transitions.png")

    @staticmethod
    def tile_id(row: int, mask: int) -> int:
        return row * Transitions.COLUMNS + mask

    @staticmethod
    def corner_set(name: str, color: str, row: int) -> dict:
        """The Tiled corner set of one terrain over the grass, whose wang ids list the corners in the order top, top right, right, bottom right, bottom, bottom left, left and top left."""
        tiles = [{"tileid": Transitions.tile_id(row, mask), "wangid": [0, (mask >> 1) & 1, 0, (mask >> 2) & 1, 0, (mask >> 3) & 1, 0, mask & 1]} for mask in range(1, 16)]
        return {"name": name, "type": "corner", "tile": -1, "colors": [{"name": name, "color": color, "tile": Transitions.tile_id(row, 15), "probability": 1}], "wangtiles": tiles}

    @staticmethod
    def transitions() -> dict:
        width, height = Tilesets.atlas_size(Transitions.COLUMNS, Transitions.GRASS + 1, Transitions.SIZE, Transitions.SIZE)
        liquid = [TiledJson.prop("liquid", "bool", True), TiledJson.prop("depth", "float", 1.5)]
        water, lava, frames = Transitions.WATER, Transitions.LAVA, Transitions.FRAMES
        tiles = [
            {
                "id": Transitions.tile_id(water, mask),
                "type": "water",
                "properties": liquid,
                "animation": [{"tileid": Transitions.tile_id(water + frame, mask), "duration": 180} for frame in range(frames)],
            }
            for mask in range(1, 16)
        ]
        tiles += [
            {"id": Transitions.tile_id(lava, mask), "type": "lava", "animation": [{"tileid": Transitions.tile_id(lava + frame, mask), "duration": 220} for frame in range(frames)]}
            for mask in range(1, 16)
        ]
        # The full lava tile also plays from each of its other frames, so a pit that mixes them shows no grid of one repeated tile.
        tiles += [
            {
                "id": Transitions.tile_id(lava + start, 15),
                "type": "lava",
                "animation": [{"tileid": Transitions.tile_id(lava + (start + frame) % frames, 15), "duration": 220} for frame in range(frames)],
            }
            for start in range(1, frames)
        ]
        document = TiledJson.tileset("transitions", "../tiles/transitions.png", width, height, Transitions.SIZE, Transitions.SIZE, tiles, **Tilesets.GRID)
        document["wangsets"] = [
            Transitions.corner_set("water", "#ff2fb3c4", Transitions.WATER),
            Transitions.corner_set("sand", "#fff3d58d", Transitions.SAND),
            Transitions.corner_set("path", "#ff8a5a32", Transitions.PATH),
            Transitions.corner_set("lava", "#ffff7043", Transitions.LAVA),
            Transitions.corner_set("grass", "#ff7bc74d", Transitions.GRASS),
        ]
        return document

    @staticmethod
    def corner(row: int, holds, column: int, line: int) -> int | None:
        """Returns the local tile of a set for a cell from whether each of its corners holds the terrain, where `holds` tells it for a vertex, or nothing when no corner holds it."""
        mask = holds(column, line) | holds(column + 1, line) << 1 | holds(column + 1, line + 1) << 2 | holds(column, line + 1) << 3
        return Transitions.tile_id(row, mask) if mask else None
