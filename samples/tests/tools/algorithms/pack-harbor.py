"""Builds the atlas of the harbor and the castle that several algorithm tests share from their painting.

The painting is `harbor-sheet.png`, a lighthouse, a buoy, a sailboat and a castle guard with a lantern over a gate that is closed, the same gate open and a keep with a blue flag and with a red one, on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project. Run it from the repository with `uv run samples/tests/tools/algorithms/pack-harbor.py <folder of the painting>`.

The tool cuts the parts, where the open gate gives one part for each of its wings, scales them and packs them into `content/algorithms/harbor.png` with their frames in `harbor.json` beside it.
"""

import json
import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image
from haylen_art.skyline_atlas import SkylineAtlas


class HarborPacker:
    """Cuts the painted parts of the harbor and the castle and packs them into their atlas."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "algorithms"
    NAMES = ("lighthouse", "buoy", "sailboat", "guard", "gate-closed", "gate-left", "gate-right", "keep-blue", "keep-red")
    SCALE = 0.5
    ATLAS_WIDTH = 1024
    GAP = 4

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painting, such as "uv run samples/tests/tools/algorithms/pack-harbor.py build/art/harbor".')
        painted = Image.read(Path(sys.argv[1]) / "harbor-sheet.png")
        boxes = PaintedSheet.parts(PaintedSheet.key(painted))
        pieces = {name: PaintedSheet.trimmed(PaintedSheet.cut(painted, box, HarborPacker.SCALE), 1) for name, box in zip(HarborPacker.NAMES, boxes, strict=True)}
        atlas, regions = SkylineAtlas.pack(pieces, HarborPacker.ATLAS_WIDTH, HarborPacker.GAP)
        atlas.write(HarborPacker.CONTENT / "harbor.png")
        frames = {name: {"frame": dict(zip("xywh", regions[name], strict=True))} for name in pieces}
        document = {"frames": frames, "meta": {"image": "harbor.png", "size": {"w": atlas.width, "h": atlas.height}}}
        (HarborPacker.CONTENT / "harbor.json").write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")


if __name__ == "__main__":
    HarborPacker.main()
