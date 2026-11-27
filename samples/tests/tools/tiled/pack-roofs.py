"""Packs the roofs of the group layers test from the painting of them made for the project.

The painting holds three roofs seen from straight above in one row on flat magenta, painted with the "codex" command line in the style of the README of the test project: red clay tiles, blue slate and golden thatch. Run it from the repository with `uv run samples/tests/tools/tiled/pack-roofs.py <painting>`. The tool keys out the magenta with the keyer of the props of the Camera tests, trims every roof, halves its size by averaging each square of four pixels, packs the roofs in a row into `content/tiled/tiles/roofs.png` with a clear gutter around each, and prints their areas for `tilesets.py`.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class RoofPacker:
    """Packs the painted roofs of the group layers test into their sheet."""

    SHEET = Path(__file__).resolve().parents[2] / "content" / "tiled" / "tiles" / "roofs.png"
    NAMES = ("clay", "slate", "thatch")
    GUTTER = 6

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the painting of the roofs, such as "uv run samples/tests/tools/tiled/pack-roofs.py roofs.png".')
        painting = Image.read(Path(sys.argv[1]))
        width = painting.width // len(RoofPacker.NAMES)
        roofs = [PaintedSheet.trimmed(PaintedSheet.key_around(painting.crop(index * width, 0, width, painting.height)), 0).halved() for index in range(len(RoofPacker.NAMES))]
        gutter = RoofPacker.GUTTER
        sheet = Image.blank(sum(roof.width for roof in roofs) + gutter * 2 * len(roofs), max(roof.height for roof in roofs) + gutter * 2)
        x = gutter
        for name, roof in zip(RoofPacker.NAMES, roofs, strict=True):
            sheet.paste(roof, x, gutter)
            print(f'("{name}", ({x}, {gutter}, {roof.width}, {roof.height})),')
            x += roof.width + gutter * 2
        sheet.write(RoofPacker.SHEET)


if __name__ == "__main__":
    RoofPacker.main()
