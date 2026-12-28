"""Builds the atlas of the hero of Haylen Quest from its painted animations.

The paintings are one sheet for each animation, `idle.png`, `walk.png`, `attack.png`, `hurt.png`, `fall.png` and `rest.png`, each with six frames in two rows on flat magenta, painted with the "codex" command line and its `$imagegen` skill in the style of the README of the sample. The knight was painted once alone, with finished characters of Haylen Island as the reference, and that picture is the reference of every sheet. Run it from the repository with `uv run samples/games/taskbar-quest/tools/pack-hero.py <folder of the paintings>`.

The tool cuts the frames, brings the sheets to one size of the head, stands every frame on the bottom of its cell with its anchor in the middle, and packs them trimmed into `content/images/hero.png` with their places, times and tags in `hero.json`. The tag `rise` plays the fall backward.
"""

import json
import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class HeroPacker:
    """Cuts the painted animations of the hero and packs their frames into one atlas."""

    IMAGES = Path(__file__).resolve().parents[1] / "content" / "images"
    # The pixels of the atlas in a pixel of the sheet of the idle, and the size of the other sheets next to it, which gives every one the same head.
    SCALE = 0.48
    SIZES: ClassVar[dict[str, float]] = {"idle": 1.0, "walk": 0.966, "attack": 1.152, "hurt": 1.184, "fall": 0.966, "rest": 0.9}
    # The place across each cell of a sheet that stands in the middle of the cell of the atlas, so a foot that stays on the ground stays in its place from frame to frame.
    ANCHORS: ClassVar[dict[str, list[int]]] = {
        "idle": [273, 268, 264, 273, 268, 264],
        "walk": [290, 272, 248, 290, 273, 248],
        "attack": [262, 240, 169, 213, 233],
        "hurt": [288, 266, 218, 263, 247],
        "fall": [231, 258, 263, 258, 225],
        "rest": [260, 260, 260, 260, 260, 260],
    }
    # How long each frame shows, in milliseconds.
    TIMES: ClassVar[dict[str, list[int]]] = {
        "idle": [220, 180, 260, 120, 220, 180],
        "walk": [125, 125, 125, 125, 125, 125],
        "attack": [80, 60, 100, 100, 90],
        "hurt": [80, 110, 90, 70, 60],
        "fall": [130, 120, 100, 120, 260],
        "rest": [300, 260, 420, 300, 340, 260],
    }
    ONCE: ClassVar[set[str]] = {"attack", "hurt", "fall"}
    PAINTED_CELL = 512
    CELL = (280, 200)
    ATLAS_WIDTH = 1024
    MARGIN = 8
    GAP = 4

    @staticmethod
    def frames(folder: Path, name: str) -> list[tuple[Image, int, int]]:
        """Returns the images of the frames of an animation with their left and top places in the cell."""
        painted = Image.read(folder / f"{name}.png")
        boxes = PaintedSheet.parts(PaintedSheet.key(painted))
        scale, margin = HeroPacker.SCALE * HeroPacker.SIZES[name], HeroPacker.MARGIN
        frames = []
        for index, anchor in enumerate(HeroPacker.ANCHORS[name]):
            box = boxes[index]
            image = PaintedSheet.cut(painted, box, scale, margin)
            left, top, right, bottom = PaintedSheet.bounds(image, 0)
            stand = PaintedSheet.bounds(image)[3] + 1
            across = (box[0] - margin - index % 3 * HeroPacker.PAINTED_CELL - anchor) * scale
            place = (round(HeroPacker.CELL[0] / 2 + across) + left, HeroPacker.CELL[1] - stand + top)
            frames.append((image.crop(left, top, right - left + 1, min(bottom + 1, stand) - top), *place))
        return frames

    @staticmethod
    def pack(images: list[Image]) -> tuple[Image, list[tuple[int, int]]]:
        """Packs the images in shelves, tallest first, and returns the atlas with the place of each one."""
        gap, places = HeroPacker.GAP, [(0, 0)] * len(images)
        x, y, shelf = gap, gap, 0
        for index in sorted(range(len(images)), key=lambda index: -images[index].height):
            image = images[index]
            if x + image.width + gap > HeroPacker.ATLAS_WIDTH:
                x, y, shelf = gap, y + shelf + gap, 0
            places[index] = (x, y)
            x, shelf = x + image.width + gap, max(shelf, image.height)

        atlas = Image.blank(HeroPacker.ATLAS_WIDTH, y + shelf + gap)
        for image, (left, top) in zip(images, places, strict=True):
            atlas.paste(image, left, top)
        return atlas, places

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/games/taskbar-quest/tools/pack-hero.py build/art/hero".')
        cut, entries, tags = [], [], []
        width, height = HeroPacker.CELL
        for name, times in HeroPacker.TIMES.items():
            tag = {"name": name, "from": len(cut), "to": len(cut) + len(times) - 1, "direction": "forward"}
            tags.append({**tag, "repeat": "1"} if name in HeroPacker.ONCE else tag)
            for index, (frame, time) in enumerate(zip(HeroPacker.frames(Path(sys.argv[1]), name), times, strict=True)):
                image, left, top = frame
                if left < 0 or top < 0 or left + image.width > width:
                    sys.exit(f'The frame {index + 1} of "{name}" reaches past its cell of {width} by {height} pixels.')
                trim = {"x": left, "y": top, "w": image.width, "h": image.height}
                entries.append({"filename": f"{name} {index}", "spriteSourceSize": trim, "sourceSize": {"w": width, "h": height}, "duration": time})
                cut.append(image)

        fall = next(tag for tag in tags if tag["name"] == "fall")
        tags.append({**fall, "name": "rise", "direction": "reverse"})
        atlas, places = HeroPacker.pack(cut)
        for entry, image, (left, top) in zip(entries, cut, places, strict=True):
            entry["frame"] = {"x": left, "y": top, "w": image.width, "h": image.height}
        atlas.write(HeroPacker.IMAGES / "hero.png")
        lines = [",\n        ".join(json.dumps(item) for item in items) for items in (entries, tags)]
        size = json.dumps({"w": atlas.width, "h": atlas.height})
        document = f'{{\n    "frames": [\n        {lines[0]}\n    ],\n    "meta": {{"image": "hero.png", "size": {size}, "frameTags": [\n        {lines[1]}\n    ]}}\n}}\n'
        (HeroPacker.IMAGES / "hero.json").write_text(document, encoding="utf-8")


if __name__ == "__main__":
    HeroPacker.main()
