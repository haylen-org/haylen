"""Builds the windmill of the test of the input of an app from its painting.

The painting is `windmill-sheet.png`, the tower of a windmill and one of its sails on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project. Run it from the repository with `uv run samples/tests/tools/plugins/pack-windmill.py <folder of the painting>`.

The tool cuts both parts, scales them and writes them into `content/plugins/windmill-tower.png` and `content/plugins/windmill-sail.png`, whose spar starts at the left end of its bottom edge.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class WindmillPacker:
    """Cuts the painted tower and sail of the windmill."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "plugins"
    NAMES = ("windmill-tower", "windmill-sail")
    SCALE = 0.6

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painting, such as "uv run samples/tests/tools/plugins/pack-windmill.py build/art/windmill".')
        painted = Image.read(Path(sys.argv[1]) / "windmill-sheet.png")
        boxes = PaintedSheet.parts(PaintedSheet.key(painted))
        for name, box in zip(WindmillPacker.NAMES, boxes, strict=True):
            PaintedSheet.trimmed(PaintedSheet.cut(painted, box, WindmillPacker.SCALE), 1).write(WindmillPacker.CONTENT / f"{name}.png")


if __name__ == "__main__":
    WindmillPacker.main()
