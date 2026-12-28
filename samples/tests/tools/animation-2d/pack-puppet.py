"""Builds the cutout puppet of the skeleton test from its paintings: the atlas of its parts and the skeleton that rigs them.

The paintings show one hero on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the test project, with finished characters of Haylen Island as the reference. The whole hero was painted first, and every sheet of parts takes that picture as its reference, so the parts share one drawing and one light: `body.png` the head, the torso without arms and the mantle, `limbs.png` a straight arm with its sleeve and a straight trouser leg, `cape.png` the cape beside two larger limbs that the puppet does not use, `ends.png` the boot and the relaxed, the closed and the open hand, `hats.png` the cap and the crown, and `head-open.png` and `head-blink.png` the head with open and with closed eyes. Run it from the repository with `uv run samples/tests/tools/animation-2d/pack-puppet.py <folder of the paintings>`.

The tool cuts the parts, scales them to the proportions of one body, packs them into `content/animation-2d/puppet.png` with their frames in `puppet.json` and writes `puppet.skeleton`: the bones, slots and attachments of `puppet_rig.py`, the inverse kinematics of the near arm and the clips of `puppet_clips.py`, `idle`, `walk`, `wave` and `flap`, whose walk reports the steps of both feet.
"""

import json
import sys
from pathlib import Path
from typing import ClassVar

from puppet_clips import PuppetClips
from puppet_part import PuppetPart
from puppet_rig import PuppetRig

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PuppetPacker:
    """Cuts the painted parts of the cutout puppet, packs them into their atlas and writes the skeleton that rigs them."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "animation-2d"
    # The parts of each painting in reading order with their sizes, which bring them to one body, and nothing for a part that another painting shows.
    SHEETS: ClassVar[dict[str, list[tuple[str, float] | None]]] = {
        "body": [None, ("torso", 0.93), ("mantle", 0.92)],
        "limbs": [("arm", 1.05), ("leg", 1.06)],
        "cape": [None, None, ("cape", 0.85)],
        "ends": [("boot", 0.82), ("hand", 0.66), ("fist", 0.66), ("open", 0.66)],
        "hats": [("cap", 0.76), ("crown", 0.52)],
        "head-open": [("head", 0.59)],
        "head-blink": [("blink", 0.59)],
    }
    ATLAS_WIDTH = 1024
    GAP = 4

    @staticmethod
    def cut(folder: Path) -> dict[str, PuppetPart]:
        """Returns the parts of every painting by their names."""
        parts = {}
        for sheet, shown in PuppetPacker.SHEETS.items():
            painted = Image.read(folder / f"{sheet}.png")
            boxes = PaintedSheet.parts(PaintedSheet.key(painted))
            parts |= {part[0]: PuppetPart(part[0], painted, box, part[1]) for part, box in zip(shown, boxes, strict=True) if part}
        return parts

    @staticmethod
    def pack(images: dict[str, Image]) -> tuple[Image, dict]:
        """Packs the parts in shelves, tallest first, and returns the atlas with the place of each part."""
        gap = PuppetPacker.GAP
        places, x, y, shelf = {}, gap, gap, 0
        for name in sorted(images, key=lambda name: -images[name].height):
            image = images[name]
            if x + image.width + gap > PuppetPacker.ATLAS_WIDTH:
                x, y, shelf = gap, y + shelf + gap, 0
            places[name] = (x, y, image.width, image.height)
            x, shelf = x + image.width + gap, max(shelf, image.height)

        atlas = Image.blank(PuppetPacker.ATLAS_WIDTH, y + shelf + gap)
        for name, (left, top, _, _) in places.items():
            atlas.paste(images[name], left, top)
        return atlas, places

    @staticmethod
    def text(value: object, depth: int, indent: str = "") -> str:
        """Returns a JSON value with the items of its first `depth` levels on lines of their own and what lies deeper on one line."""
        if depth == 0 or not isinstance(value, dict | list) or not value:
            return json.dumps(value)

        inner = indent + "    "
        if isinstance(value, dict):
            items = [f"{json.dumps(key)}: {PuppetPacker.text(item, depth - 1, inner)}" for key, item in value.items()]
        else:
            items = [PuppetPacker.text(item, depth - 1, inner) for item in value]
        opening, closing = ("{", "}") if isinstance(value, dict) else ("[", "]")
        return f"{opening}\n{inner}" + f",\n{inner}".join(items) + f"\n{indent}{closing}"

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/tests/tools/animation-2d/pack-puppet.py build/art/puppet".')
        parts = PuppetPacker.cut(Path(sys.argv[1]))
        atlas, places = PuppetPacker.pack({name: part.image for name, part in parts.items()})
        atlas.write(PuppetPacker.CONTENT / "puppet.png")
        frames = {name: {"frame": {"x": x, "y": y, "w": w, "h": h}} for name, (x, y, w, h) in places.items()}
        sheet = {"frames": frames, "meta": {"image": "puppet.png", "size": {"w": atlas.width, "h": atlas.height}}}
        (PuppetPacker.CONTENT / "puppet.json").write_text(PuppetPacker.text(sheet, 2) + "\n", encoding="utf-8")

        rig = PuppetRig(parts)
        skeleton = {
            "atlas": "puppet.json",
            "bones": rig.bones(),
            "slots": rig.slots(),
            "skins": rig.skins(),
            "ik": [{"name": "reach", "bones": ["frontUpper", "frontFore"], "target": "aim", "bendPositive": False, "mix": 0}],
            "clips": PuppetClips(rig).clips(),
        }
        (PuppetPacker.CONTENT / "puppet.skeleton").write_text(PuppetPacker.text(skeleton, 5) + "\n", encoding="utf-8")


if __name__ == "__main__":
    PuppetPacker.main()
