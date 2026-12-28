import numpy

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PaintedMap:
    """Turns the painting of an island into a piece of the map: the magenta leaves, and the band of shallow water takes the turquoise of the sea and fades out toward its border, so no island ends in a hard line."""

    SHALLOW = (0x6A, 0xDC, 0xE0)
    # The pixels over which the shallow water fades in from its border.
    FADE = 34

    @staticmethod
    def key(painted: Image) -> Image:
        keyed = PaintedSheet.key(painted)
        pixels = numpy.frombuffer(bytes(keyed.pixels), numpy.uint8).reshape(keyed.height, keyed.width, 4).astype(numpy.float64)
        shallow = PaintedMap.shallow(pixels)
        depth = PaintedMap.depth(pixels[:, :, 3] > 0, PaintedMap.FADE)
        share = numpy.clip(depth / PaintedMap.FADE, 0, 1)
        share = share * share * (3 - 2 * share)

        # The border of the painting still mixes with its background, so the whole rim takes the one color of the water.
        rim = depth <= 3
        pixels[:, :, :3] = numpy.where((shallow | rim)[:, :, None], PaintedMap.SHALLOW, pixels[:, :, :3])
        pixels[:, :, 3] = numpy.where(shallow | rim, pixels[:, :, 3] * share, pixels[:, :, 3])
        return Image(keyed.width, keyed.height, bytearray(numpy.rint(pixels).clip(0, 255).astype(numpy.uint8).tobytes()))

    @staticmethod
    def shallow(pixels: numpy.ndarray) -> numpy.ndarray:
        """Returns the pixels of the painted shallow water around the island, which is one flat cyan that reaches the border."""
        red, green, blue, alpha = (pixels[:, :, channel] for channel in range(4))
        cyan = (red < 130) & (green > 185) & (blue > 200) & (alpha > 0)
        reached = cyan & (PaintedMap.depth(alpha > 0, 12) < 12)
        while True:
            grown = reached.copy()
            grown[1:] |= reached[:-1]
            grown[:-1] |= reached[1:]
            grown[:, 1:] |= reached[:, :-1]
            grown[:, :-1] |= reached[:, 1:]
            grown &= cyan
            if (grown == reached).all():
                return reached
            reached = grown

    @staticmethod
    def depth(inside: numpy.ndarray, most: int) -> numpy.ndarray:
        """Returns how many pixels each pixel lies inside a shape, up to a number."""
        depth = numpy.zeros(inside.shape)
        left = numpy.pad(inside, 1)
        for turn in range(most):
            depth += left[1:-1, 1:-1]
            shrunk = left.copy()
            shrunk[1:] &= left[:-1]
            shrunk[:-1] &= left[1:]
            shrunk[:, 1:] &= left[:, :-1]
            shrunk[:, :-1] &= left[:, 1:]
            if turn % 2:
                shrunk[1:, 1:] &= left[:-1, :-1]
                shrunk[:-1, :-1] &= left[1:, 1:]
                shrunk[1:, :-1] &= left[:-1, 1:]
                shrunk[:-1, 1:] &= left[1:, :-1]
            left = shrunk
        return depth
