"""Cuts the icons and the creatures of the Events tests out of the sheets painted for them.

The sheets are painted with the "codex" command line in the style of the README of the test project on flat magenta: `icons.png`, twelve icons in a grid of four columns and three rows, and `creatures.png`, the bat flapping in the top row and the dragon walking in the bottom one, two frames each. Run it from the repository with `uv run samples/tests/tools/events/pack-art.py <folder of the sheets>`. The icons land in cells of 128 pixels in `content/events/icons.png`, and every creature in cells of 256 in `content/events/<name>.png`, where both of its frames keep the scale they were painted at and the second one lies with its body over the body of the first, so the wings and the legs move around a body that stays in place.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image
from haylen_art.sprite_frame import SpriteFrame


class EventArt:
    """Cuts the painted icons and creatures of the Events tests into their sheets."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "events"
    ICON = 128
    ICON_ROOM = 118
    ICON_GRID = (4, 3)
    CREATURE = 256
    CREATURE_ROOM = 236
    # Each creature with its row of the sheet and where its frames rest in their cells: on the ground line or in the middle.
    CREATURES = (("bat", 0, "middle"), ("dragon", 1, "ground"))

    @staticmethod
    def inside(keyed: Image) -> tuple[int, int, int, int]:
        """Returns the box around the parts of a cell, leaving out the small parts at its edges, which are the tips of the icons painted in the cells around it."""
        found = PaintedSheet.parts(keyed)
        largest = max((box[2] - box[0]) * (box[3] - box[1]) for box in found)
        boxes = [box for box in found if (box[2] - box[0]) * (box[3] - box[1]) * 2 > largest or (box[0] > 2 and box[1] > 2 and box[2] < keyed.width - 2 and box[3] < keyed.height - 2)]
        return min(box[0] for box in boxes), min(box[1] for box in boxes), max(box[2] for box in boxes), max(box[3] for box in boxes)

    @staticmethod
    def pack_icons(sheet: Image) -> None:
        columns, rows = EventArt.ICON_GRID
        icon_size = EventArt.ICON
        width, height = sheet.width // columns, sheet.height // rows
        result = Image.blank(icon_size * columns, icon_size * rows)
        for index in range(columns * rows):
            cell = sheet.crop(index % columns * width, index // columns * height, width, height)
            x0, y0, x1, y1 = EventArt.inside(PaintedSheet.key(cell))
            factor = EventArt.ICON_ROOM / max(x1 - x0, y1 - y0)
            icon = PaintedSheet.cut(cell, (x0, y0, x1, y1), factor)
            result.paste(icon, index % columns * icon_size + (icon_size - icon.width) // 2, index // columns * icon_size + (icon_size - icon.height) // 2)
        result.write(EventArt.CONTENT / "icons.png")
        print("Wrote icons.png.")

    @staticmethod
    def pack_creatures(sheet: Image) -> None:
        half = sheet.width // 2
        size = EventArt.CREATURE
        for name, row, rest in EventArt.CREATURES:
            keyed = [PaintedSheet.key(sheet.crop(column * half, row * half, half, half)) for column in range(2)]
            pair = Image.blank(half * 2, half)
            for column in range(2):
                pair.paste(keyed[column], column * half, 0)
            shifts = [(0, 0), SpriteFrame(half, 0, half, half).offset(pair, SpriteFrame(0, 0, half, half))]

            # The boxes count from the body, so the one that holds both frames cuts each of them around it.
            boxes = []
            for image, (shift_x, shift_y) in zip(keyed, shifts, strict=True):
                left, top, right, bottom = PaintedSheet.bounds(image, 24)
                boxes.append((left - shift_x, top - shift_y, right - shift_x, bottom - shift_y))
            x0, y0 = min(box[0] for box in boxes), min(box[1] for box in boxes)
            x1, y1 = max(box[2] for box in boxes) + 1, max(box[3] for box in boxes) + 1
            factor = EventArt.CREATURE_ROOM / max(x1 - x0, y1 - y0)
            result = Image.blank(size * 2, size)
            for column, (shift_x, shift_y) in enumerate(shifts):
                frame = PaintedSheet.cut(sheet, (column * half + x0 + shift_x, row * half + y0 + shift_y, column * half + x1 + shift_x, row * half + y1 + shift_y), factor)
                top = size - 8 - frame.height if rest == "ground" else (size - frame.height) // 2
                result.paste(frame, column * size + (size - frame.width) // 2, max(0, top))
            result.write(EventArt.CONTENT / f"{name}.png")
            print(f"Wrote {name}.png.")

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of icons.png and creatures.png, such as "uv run samples/tests/tools/events/pack-art.py sheets".')
        folder = Path(sys.argv[1])
        EventArt.CONTENT.mkdir(parents=True, exist_ok=True)
        EventArt.pack_icons(Image.read(folder / "icons.png"))
        EventArt.pack_creatures(Image.read(folder / "creatures.png"))


if __name__ == "__main__":
    EventArt.main()
