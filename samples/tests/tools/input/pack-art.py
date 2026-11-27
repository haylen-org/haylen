"""Cuts the pictures of the Input tests out of the sheets painted for them.

The sheets are painted with the "codex" command line in the style of the README of the test project on flat magenta: `devices.png`, a near white gamepad and a near white keyboard with its mouse side by side, which the tests tint, and `platform.png`, a floating platform of grass and earth whose middle stretches. Run it from the repository with `uv run samples/tests/tools/input/pack-art.py <folder of the sheets>`. It keys out the magenta, crops every picture to what it shows with a margin of a few transparent pixels and scales it so its longer side has the size of its entry, in `content/input/<name>.png`.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class InputArt:
    """Cuts the painted pictures of the Input tests into their images."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "input"
    # Each sheet with the pictures it holds in equal cells from the left, and the longer side each one is scaled to.
    SHEETS = (("devices.png", (("gamepad", 384), ("keyboard", 384))), ("platform.png", (("platform", 768),)))

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of devices.png and platform.png, such as "uv run samples/tests/tools/input/pack-art.py sheets".')
        folder = Path(sys.argv[1])
        InputArt.CONTENT.mkdir(parents=True, exist_ok=True)
        for name, pictures in InputArt.SHEETS:
            sheet = Image.read(folder / name)
            width = sheet.width // len(pictures)
            for index, (picture, longest) in enumerate(pictures):
                cell = sheet.crop(index * width, 0, width, sheet.height)
                boxes = PaintedSheet.parts(PaintedSheet.key(cell))
                box = (min(box[0] for box in boxes), min(box[1] for box in boxes), max(box[2] for box in boxes), max(box[3] for box in boxes))
                factor = longest / max(box[2] - box[0], box[3] - box[1])
                PaintedSheet.trimmed(PaintedSheet.cut(cell, box, factor), 4).write(InputArt.CONTENT / f"{picture}.png")
                print(f"Wrote {picture}.png.")


if __name__ == "__main__":
    InputArt.main()
