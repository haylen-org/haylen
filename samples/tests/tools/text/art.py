"""The grid font of LCD digits of the text tests, whose exact cells the grid font of the engine cuts."""

from typing import ClassVar

from haylen_art.png_image import Image


class GridFontArt:
    """Draws the LCD digits of the grid font."""

    GRID_CHARACTERS = "0123456789:.-"
    GRID_CELL = (12, 20)

    # The segments of each digit, named `a` to `g` clockwise from the top with `g` in the middle.
    SEGMENTS: ClassVar[dict[str, str]] = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg", "-": "g"}

    @staticmethod
    def rgb(text: str, alpha: int = 255) -> tuple[int, int, int, int]:
        return int(text[1:3], 16), int(text[3:5], 16), int(text[5:7], 16), alpha

    @staticmethod
    def put(image: Image, x: int, y: int, color: tuple[int, int, int, int]) -> None:
        if 0 <= x < image.width and 0 <= y < image.height:
            offset = (y * image.width + x) * 4
            image.pixels[offset : offset + 4] = bytes(color)

    @staticmethod
    def rect(image: Image, x: int, y: int, width: int, height: int, color: tuple[int, int, int, int]) -> None:
        for row in range(y, y + height):
            for column in range(x, x + width):
                GridFontArt.put(image, column, row, color)

    @staticmethod
    def lcd_digits() -> Image:
        """One row of equal cells in the order of `GRID_CHARACTERS`, lit segments in green over dim unlit ones."""
        width, height = GridFontArt.GRID_CELL
        image = Image.blank(width * len(GridFontArt.GRID_CHARACTERS), height)
        lit, dim = GridFontArt.rgb("#39ff7a"), GridFontArt.rgb("#39ff7a", 40)
        bars = {"a": (3, 1, 6, 2), "d": (3, 17, 6, 2), "g": (3, 9, 6, 2), "f": (1, 3, 2, 6), "b": (9, 3, 2, 6), "e": (1, 11, 2, 6), "c": (9, 11, 2, 6)}
        for index, character in enumerate(GridFontArt.GRID_CHARACTERS):
            left = index * width
            if character == ":":
                GridFontArt.rect(image, left + 5, 5, 2, 2, lit)
                GridFontArt.rect(image, left + 5, 13, 2, 2, lit)
            elif character == ".":
                GridFontArt.rect(image, left + 5, 17, 2, 2, lit)
            else:
                for name, (x, y, w, h) in bars.items():
                    GridFontArt.rect(image, left + x, y, w, h, lit if name in GridFontArt.SEGMENTS[character] else dim)
        return image
