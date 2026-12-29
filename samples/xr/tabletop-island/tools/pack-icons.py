"""Cuts the painted sheet of icons into the images of the interface, `content/ui/<name>.png`, each 128 pixels square with its middle in the middle.

The sheet holds twelve icons on flat magenta in four columns and three rows, painted by the `codex` command line in the look that the README of the sample gives the interface. Run it from the repository with the sheet as its argument:

`uv run samples/xr/tabletop-island/tools/pack-icons.py <sheet.png>`

An icon that has a picture of its own, such as `sound-off`, takes its name after the picture.
"""

import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class IconPacker:
    """Cuts, scales and centers the icons."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "ui"

    COLUMNS = 4
    SIDE = 128
    MARGIN = 3

    # The icons by the rows of the sheet.
    NAMES: ClassVar[list[str]] = ["raise", "lower", "rain", "plant", "time", "crab", "sheep", "gull", "duck", "cottage", "whale", "sound"]

    @staticmethod
    def main() -> None:
        sheet = Image.read(Path(sys.argv[1]))
        IconPacker.FOLDER.mkdir(parents=True, exist_ok=True)
        if len(sys.argv) > 2:
            IconPacker.write(sheet, sys.argv[2])
            return

        cell = sheet.width // IconPacker.COLUMNS
        for index, name in enumerate(IconPacker.NAMES):
            left, top = index % IconPacker.COLUMNS * cell, index // IconPacker.COLUMNS * cell
            IconPacker.write(sheet.crop(left, top, cell, cell), name)

    @staticmethod
    def write(cell: Image, name: str) -> None:
        IconPacker.icon(cell).write(IconPacker.FOLDER / f"{name}.png")
        print(f"Wrote `{name}.png`.")

    @staticmethod
    def icon(cell: Image) -> Image:
        """Returns the subject of a cell on a clear square, as large as the square allows."""
        left, top, right, bottom = PaintedSheet.bounds(PaintedSheet.key(cell))
        room = IconPacker.SIDE - 2 * IconPacker.MARGIN
        factor = room / max(right - left + 1, bottom - top + 1)
        cut = PaintedSheet.trimmed(PaintedSheet.cut(cell, (left, top, right + 1, bottom + 1), factor), 0)
        result = Image(IconPacker.SIDE, IconPacker.SIDE, bytearray(IconPacker.SIDE * IconPacker.SIDE * 4))
        across, down = (IconPacker.SIDE - cut.width) // 2, (IconPacker.SIDE - cut.height) // 2
        for row in range(cut.height):
            start = ((down + row) * IconPacker.SIDE + across) * 4
            result.pixels[start : start + cut.width * 4] = cut.pixels[row * cut.width * 4 : (row + 1) * cut.width * 4]
        return result


if __name__ == "__main__":
    IconPacker.main()
