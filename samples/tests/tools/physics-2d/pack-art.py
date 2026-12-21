"""Cuts the pictures of the Physics tests out of the three sheets painted for them.

The sheets are the vehicles, the props and the planets, painted with the "codex" command line in the style of the README of the test project on a transparent background, each a grid of equal cells with one object in every cell. Run it from the repository with `uv run samples/tests/tools/physics-2d/pack-art.py <folder of vehicles.png, props.png and space.png>`. The tool crops every cell to the pixels that show, keeps a margin of a few transparent pixels, scales the object so its longer side has the size of its entry and writes it to `content/physics-2d/<name>.png`. Scaling blends the magenta the sheets were painted on into a few pixels of the outlines, so run `uv run python -m haylen_art.image_edges --clean` on the pictures it wrote.
"""

import sys
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PhysicsArt:
    """Cuts the painted pictures of the Physics tests into their images."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "physics-2d"
    MARGIN = 4
    # The alpha above which a pixel of a sheet shows.
    SHOWN = 8
    # Each sheet with its grid of columns and rows and its objects in reading order, with the longer side each one is scaled to, where no test uses the object of a cell that has no name.
    SHEETS = (
        ("vehicles.png", 3, 2, (("car", 384), ("wheel", 160), ("race-car", 256), ("lander", 256), ("ship", 192), ("cannon", 320))),
        ("props.png", 4, 2, (("crate", 160), ("steel-crate", 160), ("barrel", 192), (None, 0), (None, 0), (None, 0), ("flag", 192), ("coin", 96))),
        ("space.png", 2, 2, (("planet-grass", 384), ("planet-ice", 384), ("planet-desert", 384), ("planet-gas", 384))),
    )

    @staticmethod
    def framed(image: Image) -> Image:
        """Returns the image inside a transparent margin, so linear filtering never cuts its outline."""
        margin = PhysicsArt.MARGIN
        result = Image.blank(image.width + margin * 2, image.height + margin * 2)
        result.paste(image, margin, margin)
        return result

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the painted sheets, such as "uv run samples/tests/tools/physics-2d/pack-art.py sheets".')
        folder = Path(sys.argv[1])
        PhysicsArt.CONTENT.mkdir(parents=True, exist_ok=True)
        for name, columns, rows, objects in PhysicsArt.SHEETS:
            sheet = Image.read(folder / name)
            width, height = sheet.width // columns, sheet.height // rows
            for index, (piece, longest) in enumerate(objects):
                if piece is None:
                    continue
                cell = sheet.crop((index % columns) * width, (index // columns) * height, width, height)
                left, top, right, bottom = PaintedSheet.bounds(cell, PhysicsArt.SHOWN)
                cropped = cell.crop(left, top, right + 1 - left, bottom + 1 - top)
                factor = (longest - PhysicsArt.MARGIN * 2) / max(cropped.width, cropped.height)
                PhysicsArt.framed(PaintedSheet.scaled(cropped, factor)).write(PhysicsArt.CONTENT / f"{piece}.png")
                print(f"Wrote {piece}.png.")


if __name__ == "__main__":
    PhysicsArt.main()
