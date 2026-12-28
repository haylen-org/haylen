"""Builds the atlases of the creatures of the procedural generation tests from their painted parts.

The paintings are sheets of parts on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project, with finished creatures of Haylen Island as the reference: `spider-parts.png`, `centipede-parts.png`, a sheet for each of the four monsters, `monster-1.png` to `monster-4.png`, and `monster-faces.png` with their eyes and mouths. Each creature was painted whole first, and that picture is the reference of its parts. Run it from the repository with `uv run samples/tests/tools/procedural-2d/pack-creatures.py <folder of the paintings>`.

The tool cuts the parts, whose purples lie close to the magenta, so it only takes out the magenta around them, scales them and packs them into `content/procedural-2d/crawlers.png` and `content/procedural-2d/monsters.png` with their frames in JSON files beside them.
"""

import json
import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image
from haylen_art.skyline_atlas import SkylineAtlas


class CreaturePacker:
    """Cuts the painted parts of the creatures and packs them into their atlases."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "procedural-2d"
    # The sheets of each atlas with the size their parts take in it and the names of the parts in reading order, and nothing for a part that no creature uses.
    ATLASES: ClassVar[dict[str, dict[str, tuple[float, list[str | None]]]]] = {
        "crawlers": {
            "spider-parts": (0.62, ["spider-abdomen", "spider-head", "spider-thigh", "spider-shin", "spider-foot"]),
            "centipede-parts": (0.4, ["centipede-head", "centipede-segment", "centipede-tail", "centipede-antenna", "centipede-thigh", "centipede-shin"]),
        },
        "monsters": {
            "monster-1": (0.72, ["fluff-body", "fluff-arm", "fluff-fist", "fluff-leg"]),
            "monster-2": (0.72, ["spike-body", "spike-arm", "spike-fist", "spike-leg"]),
            "monster-3": (0.72, ["bell-body", "bell-tentacle", None]),
            "monster-4": (0.72, ["troll-body", "troll-arm", "troll-fist", "troll-leg"]),
            "monster-faces": (0.6, ["mouth-fangs", "eye", "iris", "mouth-tooth", "eye-closed", "mouth-tusks", "roar-round", "mouth-laugh", "roar-wide"]),
        },
    }
    ATLAS_WIDTH = 1024
    MARGIN = 8
    GAP = 4

    @staticmethod
    def cut(sheet: Path, scale: float, names: list[str | None]) -> dict[str, Image]:
        """Returns the parts of a sheet by their names, scaled while the magenta still surrounds them."""
        painted, margin = Image.read(sheet), CreaturePacker.MARGIN
        parts = {}
        for name, (left, top, right, bottom) in zip(names, PaintedSheet.parts(PaintedSheet.key_around(painted)), strict=True):
            if name is None:
                continue

            piece = painted.crop(left - margin, top - margin, right - left + 2 * margin, bottom - top + 2 * margin)
            parts[name] = PaintedSheet.trimmed(PaintedSheet.key_around(PaintedSheet.scaled(piece, scale)), 1)
        return parts

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/tests/tools/procedural-2d/pack-creatures.py build/art/creatures".')
        for name, sheets in CreaturePacker.ATLASES.items():
            pieces = {}
            for sheet, (scale, names) in sheets.items():
                pieces |= CreaturePacker.cut(Path(sys.argv[1]) / f"{sheet}.png", scale, names)
            atlas, regions = SkylineAtlas.pack(pieces, CreaturePacker.ATLAS_WIDTH, CreaturePacker.GAP)
            atlas.write(CreaturePacker.CONTENT / f"{name}.png")
            frames = {piece: {"frame": dict(zip("xywh", regions[piece], strict=True))} for piece in pieces}
            document = {"frames": frames, "meta": {"image": f"{name}.png", "size": {"w": atlas.width, "h": atlas.height}}}
            (CreaturePacker.CONTENT / f"{name}.json").write_text(json.dumps(document, indent=4) + "\n", encoding="utf-8")


if __name__ == "__main__":
    CreaturePacker.main()
