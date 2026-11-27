"""Builds the walker sheet of the Sprites and Animation tests from the three sheets of it painted for the project.

The paintings are the idle, run and attack frames of the walker in grids of four columns and two rows of cells of 384 by 512 pixels on flat magenta, painted with the "codex" command line in the style of the README of the test project. Run it from the repository with `uv run samples/tests/tools/sprites/pack-walker.py <folder of idle.png, run.png and attack.png>`. The tool keys out the magenta around the walker and in its gaps, unmixing it from the outline it borders so the purple of the vest stays whole, scales each clip so the walker keeps one size, measured from the yellow headband down to the feet in a frame of the clip that stands upright, the run at the size of the idle, and writes `content/sprites/sheets/walker.png`: cells of 256 pixels in eight columns, the idle frames in the first row, the run in the second and the attack in the third. Every frame puts the middle of its head and torso on the middle of its cell, and each clip puts the lowest feet of its frames on the ground line of the cells, with the frames where both feet leave the ground at most `LIFT` above it, so the run keeps a natural bounce and no clip drifts.
"""

import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class WalkerPacker:
    """Packs the painted frames of the walker into the sheet of its clips."""

    SHEET = Path(__file__).resolve().parents[2] / "content" / "sprites" / "sheets" / "walker.png"
    CELL = 256
    COLUMNS = 8
    GROUND = 248
    HEIGHT = 228
    # The highest the feet of a frame go above the ground line, in pixels of a cell.
    LIFT = 14
    PAINTED = (384, 512)
    # Each clip with its count of frames and the frame that stands upright like the first idle frame, which sets the size of the clip, or nothing for a clip painted at the size of the idle.
    CLIPS: ClassVar[tuple[tuple[str, int, int | None], ...]] = (("idle", 4, 1), ("run", 8, None), ("attack", 6, 6))

    @staticmethod
    def bounds(image: Image) -> tuple[int, int, int, int, float]:
        """Returns the visible box of a frame and the middle of its head and torso."""
        lit = [(x, y) for y in range(image.height) for x in range(image.width) if image.alpha(x, y) > PaintedSheet.VISIBLE]
        xs = [x for x, _ in lit]
        ys = [y for _, y in lit]
        top, bottom = min(ys), max(ys)
        upper = [x for x, y in lit if y <= top + (bottom - top) * 0.55]
        return min(xs), top, max(xs), bottom, sum(upper) / len(upper)

    @staticmethod
    def is_headband(image: Image, x: int, y: int) -> bool:
        """Tells whether a visible pixel is the yellow of the headband."""
        offset = (y * image.width + x) * 4
        red, green, blue = image.pixels[offset : offset + 3]
        return image.alpha(x, y) > PaintedSheet.VISIBLE and red > 200 and green > 160 and blue < 100

    @staticmethod
    def stature(image: Image) -> int:
        """Returns the height from the yellow headband down to the feet, which is the same in every frame that stands upright."""
        feet = max(y for y in range(image.height) for x in range(image.width) if image.alpha(x, y) > PaintedSheet.VISIBLE)
        band = sorted(y for y in range(image.height) for x in range(image.width) if WalkerPacker.is_headband(image, x, y))
        return feet - band[len(band) // 4]

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/tests/tools/sprites/pack-walker.py walker".')
        folder = Path(sys.argv[1])
        frames = {}
        for clip, count, _ in WalkerPacker.CLIPS:
            painting = Image.read(folder / f"{clip}.png")
            frames[clip] = [PaintedSheet.key_around(painting.crop(index % 4 * WalkerPacker.PAINTED[0], index // 4 * WalkerPacker.PAINTED[1], *WalkerPacker.PAINTED)) for index in range(count)]

        _, top, _, bottom, _ = WalkerPacker.bounds(frames["idle"][0])
        factor = WalkerPacker.HEIGHT / (bottom - top + 1)
        standing = WalkerPacker.stature(frames["idle"][0])
        cell = WalkerPacker.CELL
        sheet = Image.blank(cell * WalkerPacker.COLUMNS, cell * len(WalkerPacker.CLIPS))
        for row, (clip, _, upright) in enumerate(WalkerPacker.CLIPS):
            size = factor if upright is None else factor * standing / WalkerPacker.stature(frames[clip][upright - 1])
            images = [PaintedSheet.scaled(frame, size) for frame in frames[clip]]
            ground = max(WalkerPacker.bounds(image)[3] for image in images)
            for column, image in enumerate(images):
                _, _, _, bottom, torso = WalkerPacker.bounds(image)
                left, top = round(cell / 2 - torso), WalkerPacker.GROUND - ground + max(0, ground - bottom - WalkerPacker.LIFT)
                for y in range(image.height):
                    for x in range(image.width):
                        cell_x, cell_y = left + x, top + y
                        offset = (y * image.width + x) * 4
                        # The scaling leaves a faint rim of the magenta around the frame, which no pixel of the walker is.
                        if image.pixels[offset + 3] < 8:
                            continue
                        if not (0 <= cell_x < cell and 0 <= cell_y < cell):
                            sys.exit(f"Frame {column + 1} of the {clip} clip does not fit its cell, so it needs to be painted smaller.")
                        target = ((row * cell + cell_y) * sheet.width + column * cell + cell_x) * 4
                        sheet.pixels[target : target + 4] = image.pixels[offset : offset + 4]
        sheet.write(WalkerPacker.SHEET)


if __name__ == "__main__":
    WalkerPacker.main()
