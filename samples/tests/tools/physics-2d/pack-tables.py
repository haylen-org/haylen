"""Builds the art of the pinball and the pool of the 2D physics tests from their paintings.

The paintings were painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project, with finished art of Haylen Island as the reference: `pinball-field.png` the picture of the playfield, and on flat magenta `pinball-parts.png` the bumper, the lit bumper, the ball, a lamp, a flipper, a kicker, the plunger and the gate, `pool-table.png` the table seen from above, and `pool-balls.png` the cue ball, the fifteen balls and the cue. Run it from the repository with `uv run samples/tests/tools/physics-2d/pack-tables.py <folder of the paintings>`.

The tool cuts the parts, scales them and packs them into `content/physics-2d/tables.png` with their frames in `tables.json`, and writes the playfield and the pool table as pictures of their own. The tests take the places of the pockets and the cushions from the painted table.
"""

import json
import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image
from haylen_art.skyline_atlas import SkylineAtlas


class TablePacker:
    """Cuts the painted parts of the pinball and the pool and packs them into their atlas."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "physics-2d"
    # The sheets of parts with the size they take in the atlas and the names of the parts in reading order.
    SHEETS: ClassVar[dict[str, tuple[float, list[str]]]] = {
        "pinball-parts": (0.8, ["bumper", "bumper-lit", "ball", "lamp", "flipper", "kicker", "plunger", "gate"]),
        "pool-balls": (0.6, [*(f"pool-{number}" for number in range(16)), "cue"]),
    }
    FIELD_SCALE = 0.9
    ATLAS_WIDTH = 1024
    GAP = 4

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/tests/tools/physics-2d/pack-tables.py build/art/tables".')
        folder = Path(sys.argv[1])
        pieces = {}
        for sheet, (scale, names) in TablePacker.SHEETS.items():
            painted = Image.read(folder / f"{sheet}.png")
            boxes = PaintedSheet.parts(PaintedSheet.key(painted))
            pieces |= {name: PaintedSheet.trimmed(PaintedSheet.cut(painted, box, scale, around=True), 1) for name, box in zip(names, boxes, strict=True)}

        atlas, regions = SkylineAtlas.pack(pieces, TablePacker.ATLAS_WIDTH, TablePacker.GAP)
        atlas.write(TablePacker.CONTENT / "tables.png")
        frames = {name: {"frame": dict(zip("xywh", regions[name], strict=True))} for name in pieces}
        document = {"frames": frames, "meta": {"image": "tables.png", "size": {"w": atlas.width, "h": atlas.height}}}
        (TablePacker.CONTENT / "tables.json").write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")

        PaintedSheet.scaled(Image.read(folder / "pinball-field.png"), TablePacker.FIELD_SCALE).write(TablePacker.CONTENT / "pinball-field.png")
        table = PaintedSheet.key(Image.read(folder / "pool-table.png"))
        left, top, right, bottom = PaintedSheet.bounds(table)
        table.crop(left, top, right - left + 1, bottom - top + 1).write(TablePacker.CONTENT / "pool-table.png")


if __name__ == "__main__":
    TablePacker.main()
