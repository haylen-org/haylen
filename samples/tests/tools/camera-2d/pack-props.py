"""Packs the props of the island of the Camera tests from the sheet of them painted for the project.

The painting holds twelve props in a grid of four columns and three rows on flat magenta, painted with the "codex" command line in the style of the README of the test project: the shrine, the cottage, the well, the signpost, the stump, the log, the mushrooms, the flowering bush, the reeds, the lily pads, the barrel and the campfire. Run it from the repository with `uv run samples/tests/tools/camera-2d/pack-props.py <painting>`. The tool keys out the magenta around each prop and in its gaps, unmixing it from the outline it borders, so the pinks inside the props stay whole, trims every prop to its pixels, packs them in rows into `content/camera-2d/props.png` with a clear gutter around each, and prints the area of each prop for `source/categories/camera-2d/world.lua`.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PropPacker:
    """Packs the painted props of the island of the Camera tests into their sheet."""

    SHEET = Path(__file__).resolve().parents[2] / "content" / "camera-2d" / "props.png"
    NAMES = ("shrine", "cottage", "well", "signpost", "stump", "log", "mushrooms", "flowers", "reeds", "lilies", "barrel", "campfire")
    COLUMNS, ROWS = 4, 3
    WIDTH = 1024
    GUTTER = 6

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the painting of the props, such as "uv run samples/tests/tools/camera-2d/pack-props.py props-sheet.png".')
        painting = Image.read(Path(sys.argv[1]))
        cell_width, cell_height = painting.width // PropPacker.COLUMNS, painting.height // PropPacker.ROWS
        props = []
        for index, name in enumerate(PropPacker.NAMES):
            cell = painting.crop(index % PropPacker.COLUMNS * cell_width, index // PropPacker.COLUMNS * cell_height, cell_width, cell_height)
            props.append((name, PaintedSheet.trimmed(PaintedSheet.key_around(cell), 0)))

        # Rows from the left, each as tall as its tallest prop.
        places, x, y, row = [], PropPacker.GUTTER, PropPacker.GUTTER, 0
        for name, image in props:
            if x + image.width + PropPacker.GUTTER > PropPacker.WIDTH:
                x, y, row = PropPacker.GUTTER, y + row + PropPacker.GUTTER * 2, 0
            places.append((name, image, x, y))
            x, row = x + image.width + PropPacker.GUTTER * 2, max(row, image.height)
        sheet = Image.blank(PropPacker.WIDTH, y + row + PropPacker.GUTTER)
        for name, image, left, top in places:
            sheet.paste(image, left, top)
            print(f"{name} = {{{left}, {top}, {image.width}, {image.height}}}")
        sheet.write(PropPacker.SHEET)


if __name__ == "__main__":
    PropPacker.main()
