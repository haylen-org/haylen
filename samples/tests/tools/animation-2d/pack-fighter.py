"""Builds the fighter atlas and the training dummy of the Animation tests from their paintings.

The paintings are `fighter-sheet.png`, the four frames of a punch in a grid of two columns and two rows of cells of 768 by 512 pixels, and `dummy.png`, the training dummy alone, both on flat magenta and painted with the "codex" command line in the style of the README of the test project. Run it from the repository with `uv run samples/tests/tools/animation-2d/pack-fighter.py <folder of the paintings>`.

The tool scales the frames so the fighter stands `HEIGHT` pixels tall, puts the feet of every frame on one line and the head and torso of the guard, the wind-up and the recovery over one point, while the punch keeps its feet where the guard has them and leans forward, and packs the frames side by side into `content/animation-2d/fighter.png`. It writes `fighter.json` with the tag `punch`, the event `swing` of the third frame and the slices it measures on the frames: `body`, the box of the head and the legs of every frame with the pivot of the feet, `hit`, the box of the glove on the third frame, and `hand`, the point in the middle of the front glove. The dummy is scaled so the middle of its target sits at the height of the glove of the punch, into `content/animation-2d/dummy.png`.
"""

import json
import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class FighterPacker:
    """Packs the painted frames of the punch of the fighter into its atlas with its slices, and the training dummy beside it."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "animation-2d"
    CELL = (768, 512)
    FRAMES = 4
    PUNCH = 2
    HEIGHT = 400
    MARGIN = 4
    DURATIONS = (120, 120, 120, 200)
    # The outline and the cuff around the red of a glove, in pixels of a frame.
    GLOVE_RIM = 16
    # The height of the middle of the target of the painted dummy, as a share of the dummy from its foot.
    TARGET = 0.59

    @staticmethod
    def visible(frame: Image) -> list[tuple[int, int]]:
        return [(x, y) for y in range(frame.height) for x in range(frame.width) if frame.alpha(x, y) > PaintedSheet.VISIBLE]

    @staticmethod
    def color(frame: Image, x: int, y: int) -> tuple[int, int, int]:
        offset = (y * frame.width + x) * 4
        red, green, blue = frame.pixels[offset : offset + 3]
        return red, green, blue

    @staticmethod
    def is_glove(frame: Image, x: int, y: int) -> bool:
        """Tells whether a pixel is the red of a glove."""
        red, green, blue = FighterPacker.color(frame, x, y)
        return red > 170 and green < 90 and blue < 90

    @staticmethod
    def is_headband_tail(frame: Image, x: int, y: int) -> bool:
        """Tells whether a pixel is the teal of the tails of the headband."""
        red, green, blue = FighterPacker.color(frame, x, y)
        return green > 140 and blue > 150 and red < 120

    @staticmethod
    def anchor(frame: Image, index: int) -> tuple[float, int]:
        """Returns the point of a frame that lines it up with the others: the middle of the head and torso above the feet, or for the punch, which leans forward, the middle of the feet."""
        lit = FighterPacker.visible(frame)
        top, bottom = min(y for _, y in lit), max(y for _, y in lit)
        if index == FighterPacker.PUNCH:
            feet = [x for x, y in lit if y >= bottom - (bottom - top) * 0.15]
            return sum(feet) / len(feet), bottom
        torso = [x for x, y in lit if y <= top + (bottom - top) * 0.55]
        return sum(torso) / len(torso), bottom

    @staticmethod
    def gloves(frame: Image) -> list[tuple[int, int, int, int]]:
        """Returns the boxes of the red gloves of a frame, from the back glove to the front one."""
        red = {(x, y) for x, y in FighterPacker.visible(frame) if FighterPacker.is_glove(frame, x, y)}
        boxes = []
        while red:
            stack = [red.pop()]
            group = []
            while stack:
                x, y = stack.pop()
                group.append((x, y))
                for neighbour in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if neighbour in red:
                        red.remove(neighbour)
                        stack.append(neighbour)
            if len(group) > 200:
                xs, ys = [x for x, _ in group], [y for _, y in group]
                boxes.append((min(xs), min(ys), max(xs), max(ys)))
        return sorted(boxes, key=lambda box: box[0] + box[2])

    @staticmethod
    def body(frame: Image, glove: tuple[int, int, int, int]) -> tuple[int, int, int, int]:
        """Returns the box of the head and the legs of a frame, measured on the rows above and below the front glove, so the arm that reaches past them stays out, and without the teal tails of the headband that fly behind the head."""
        lit = FighterPacker.visible(frame)
        top, bottom = min(y for _, y in lit), max(y for _, y in lit)
        outside = [(x, y) for x, y in lit if y < glove[1] - FighterPacker.GLOVE_RIM or y > glove[3] + FighterPacker.GLOVE_RIM]
        xs = [x for x, y in outside if not FighterPacker.is_headband_tail(frame, x, y)]
        return min(xs), top, max(xs), bottom

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/tests/tools/animation-2d/pack-fighter.py build/art/anim".')
        folder = Path(sys.argv[1])
        painted = Image.read(folder / "fighter-sheet.png")
        cells = [painted.crop(index % 2 * FighterPacker.CELL[0], index // 2 * FighterPacker.CELL[1], *FighterPacker.CELL) for index in range(FighterPacker.FRAMES)]
        standing = PaintedSheet.bounds(PaintedSheet.key(cells[0]))
        factor = FighterPacker.HEIGHT / (standing[3] - standing[1] + 1)
        frames = [PaintedSheet.cut(cell, (0, 0, cell.width, cell.height), factor, margin=0) for cell in cells]

        # Every frame moves so its anchor lands on the anchor of the guard, and the frames share the smallest box that holds them all.
        guard_x, ground = FighterPacker.anchor(frames[0], 0)
        offsets = []
        for index, frame in enumerate(frames):
            x, bottom = FighterPacker.anchor(frame, index)
            if index == FighterPacker.PUNCH:
                x += guard_x - FighterPacker.anchor(frames[0], FighterPacker.PUNCH)[0]
            offsets.append((round(guard_x - x), ground - bottom))
        boxes = [PaintedSheet.bounds(frame) for frame in frames]
        margin = FighterPacker.MARGIN
        left = min(box[0] + dx for box, (dx, _) in zip(boxes, offsets, strict=True)) - margin
        top = min(box[1] + dy for box, (_, dy) in zip(boxes, offsets, strict=True)) - margin
        right = max(box[2] + dx for box, (dx, _) in zip(boxes, offsets, strict=True)) + margin
        width, height = right - left + 1, ground - top + 1 + margin
        pivot = (round(FighterPacker.anchor(frames[0], FighterPacker.PUNCH)[0]) - left, ground - top)

        sheet = Image.blank(width * FighterPacker.FRAMES, height)
        frame_entries, body_keys, hand_keys = [], [], []
        hit = None
        for index, (frame, (dx, dy)) in enumerate(zip(frames, offsets, strict=True)):
            placed = Image.blank(width, height)
            for y in range(frame.height):
                for x in range(frame.width):
                    tx, ty = x + dx - left, y + dy - top
                    offset = (y * frame.width + x) * 4
                    if frame.pixels[offset + 3] and 0 <= tx < width and 0 <= ty < height:
                        target = (ty * width + tx) * 4
                        placed.pixels[target : target + 4] = frame.pixels[offset : offset + 4]
            sheet.paste(placed, index * width, 0)

            front = FighterPacker.gloves(placed)[-1]
            bx0, by0, bx1, by1 = FighterPacker.body(placed, front)
            body_keys.append({"frame": index, "bounds": {"x": bx0, "y": by0, "w": bx1 - bx0 + 1, "h": by1 - by0 + 1}, "pivot": {"x": pivot[0] - bx0, "y": pivot[1] - by0}})
            middle = ((front[0] + front[2]) // 2, (front[1] + front[3]) // 2)
            hand_keys.append({"frame": index, "bounds": {"x": middle[0] - 2, "y": middle[1] - 2, "w": 4, "h": 4}})
            if index == FighterPacker.PUNCH:
                hit = {"x": front[0], "y": front[1], "w": front[2] - front[0] + 1, "h": front[3] - front[1] + 1}
                glove_height = pivot[1] - middle[1]
            frame_entries.append({"filename": f"punch {index}", "frame": {"x": index * width, "y": 0, "w": width, "h": height}, "duration": FighterPacker.DURATIONS[index]})
        frame_entries[FighterPacker.PUNCH]["data"] = "swing"
        sheet.write(FighterPacker.CONTENT / "fighter.png")

        punch = FighterPacker.PUNCH
        atlas = {
            "frames": frame_entries,
            "meta": {
                "image": "fighter.png",
                "size": {"w": sheet.width, "h": sheet.height},
                "frameTags": [{"name": "punch", "from": 0, "to": FighterPacker.FRAMES - 1, "direction": "forward"}],
                "slices": [
                    {"name": "body", "keys": body_keys},
                    {"name": "hit", "keys": [{"frame": punch, "bounds": hit}, {"frame": punch + 1, "bounds": {"x": 0, "y": 0, "w": 0, "h": 0}}]},
                    {"name": "hand", "data": "point", "keys": hand_keys},
                ],
            },
        }
        (FighterPacker.CONTENT / "fighter.json").write_text(json.dumps(atlas, indent=4) + "\n", encoding="utf-8")

        dummy = Image.read(folder / "dummy.png")
        standing = PaintedSheet.bounds(PaintedSheet.key(dummy))
        scale = glove_height / FighterPacker.TARGET / (standing[3] - standing[1] + 1)
        PaintedSheet.trimmed(PaintedSheet.cut(dummy, standing, scale)).write(FighterPacker.CONTENT / "dummy.png")


if __name__ == "__main__":
    FighterPacker.main()
