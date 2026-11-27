"""The images of the Tiled tests that come from the paintings instead of being painted: the sky of the parallax map, a gradient of a clear day, and the sea under the island of the group layers test, the first frame of the painted water."""

from pathlib import Path

from tilesets import Tilesets
from transitions import Transitions

from haylen_art.png_image import Image


class TiledImages:
    """Draws the sky and the sea of the maps of the Tiled tests."""

    IMAGES = Path(__file__).resolve().parents[2] / "content" / "tiled" / "images"
    # The sky from its top to the horizon: a deep blue that pales into the haze over the hills.
    SKY = ((0.0, (74, 156, 226)), (0.6, (142, 205, 244)), (1.0, (214, 238, 250)))

    @staticmethod
    def write_sky() -> None:
        width, height = 16, 384
        image = Image.blank(width, height)
        for y in range(height):
            share = y / (height - 1)
            for (start, low), (end, high) in zip(TiledImages.SKY, TiledImages.SKY[1:], strict=False):
                if start <= share <= end:
                    mix = (share - start) / (end - start)
                    color = tuple(round(a + (b - a) * mix) for a, b in zip(low, high, strict=True))
            for x in range(width):
                image.pixels[(y * width + x) * 4 : (y * width + x) * 4 + 4] = bytes((*color, 255))
        image.write(TiledImages.IMAGES / "sky.png")

    @staticmethod
    def write_sea() -> None:
        Transitions.texture(Image.read(Transitions.TILES / "terrain.png"), Tilesets.WATER).write(TiledImages.IMAGES / "sea.png")
