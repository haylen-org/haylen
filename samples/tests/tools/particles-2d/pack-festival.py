"""Builds the atlas of the night festival that several particle tests share from its painting.

The painting is `festival-sheet.png`, two market stalls, a brazier, a cauldron, a red and a yellow paper lantern, a string of pennants and a clay pot on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project. Run it from the repository with `uv run samples/tests/tools/particles-2d/pack-festival.py <folder of the painting>`.

The tool cuts the parts, scales them and packs them into `content/particles-2d/festival.png` with their frames in `festival.json` beside it.
"""

import json
import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image
from haylen_art.skyline_atlas import SkylineAtlas


class FestivalPacker:
    """Cuts the painted parts of the festival and packs them into their atlas."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "particles-2d"
    NAMES = ("stall-red", "stall-blue", "brazier", "cauldron", "lantern-red", "lantern-yellow", "pennants", "pot")
    SCALE = 0.6
    ATLAS_WIDTH = 1024
    GAP = 4

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painting, such as "uv run samples/tests/tools/particles-2d/pack-festival.py build/art/festival".')
        painted = Image.read(Path(sys.argv[1]) / "festival-sheet.png")
        boxes = PaintedSheet.parts(PaintedSheet.key(painted))
        pieces = {name: PaintedSheet.trimmed(PaintedSheet.cut(painted, box, FestivalPacker.SCALE), 1) for name, box in zip(FestivalPacker.NAMES, boxes, strict=True)}
        atlas, regions = SkylineAtlas.pack(pieces, FestivalPacker.ATLAS_WIDTH, FestivalPacker.GAP)
        atlas.write(FestivalPacker.CONTENT / "festival.png")
        frames = {name: {"frame": dict(zip("xywh", regions[name], strict=True))} for name in pieces}
        document = {"frames": frames, "meta": {"image": "festival.png", "size": {"w": atlas.width, "h": atlas.height}}}
        (FestivalPacker.CONTENT / "festival.json").write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")


if __name__ == "__main__":
    FestivalPacker.main()
