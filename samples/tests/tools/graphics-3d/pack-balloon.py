"""Cuts the hot air balloon of the panorama test out of its painting.

The painting is `balloon-sheet.png`, a balloon with stripes over a wicker basket on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project. Run it from the repository with `uv run samples/tests/tools/graphics-3d/pack-balloon.py <folder of the painting>`. The tool keys the magenta out, scales the balloon to `HEIGHT` pixels and writes `content/graphics-3d/balloon.png`.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class BalloonPacker:
    """Cuts the painted balloon and writes it at the size that the panorama draws."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "graphics-3d"
    HEIGHT = 256

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painting, such as "uv run samples/tests/tools/graphics-3d/pack-balloon.py build/art/panorama".')
        painted = Image.read(Path(sys.argv[1]) / "balloon-sheet.png")
        box = PaintedSheet.parts(PaintedSheet.key(painted))[0]
        balloon = PaintedSheet.cut(painted, box, BalloonPacker.HEIGHT / (box[3] - box[1]))
        PaintedSheet.trimmed(balloon, 1).write(BalloonPacker.CONTENT / "balloon.png")


if __name__ == "__main__":
    BalloonPacker.main()
