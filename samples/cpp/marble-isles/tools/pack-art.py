"""Cuts the paintings of the game into the pictures of its interface, in `content/ui/`.

The paintings are made with the "codex" command line and its `$imagegen` skill on flat magenta, in the style that the README of the sample describes: `logo.png` with the title and `icons.png` with four rows of four icons. Run it from the repository with `uv run samples/cpp/marble-isles/tools/pack-art.py <folder of the paintings>`. It writes WebP pictures with the "cwebp" command.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image


class PackArt:
    """Keys the magenta out of the paintings and writes what shows."""

    CONTENT = Path(__file__).resolve().parents[1] / "content" / "ui"
    ICONS = ("star", "star-empty", "coin", "clock", "pause", "back", "previous", "next", "hop", "music", "sound", "lock")
    COLUMNS = 4
    ICON_SIZE = 128
    LOGO_WIDTH = 900

    @staticmethod
    def cut_icons(sheet: Image) -> None:
        cell = sheet.width // PackArt.COLUMNS
        for index, name in enumerate(PackArt.ICONS):
            left, top = index % PackArt.COLUMNS * cell, index // PackArt.COLUMNS * cell
            piece = sheet.crop(left, top, cell, cell)
            box = PaintedSheet.bounds(PaintedSheet.key(piece))
            longest = max(box[2] - box[0], box[3] - box[1]) + 1
            icon = PaintedSheet.trimmed(PaintedSheet.cut(piece, box, (PackArt.ICON_SIZE - 6) / longest), 0)

            square = Image.blank(PackArt.ICON_SIZE, PackArt.ICON_SIZE)
            square.paste(icon, (PackArt.ICON_SIZE - icon.width) // 2, (PackArt.ICON_SIZE - icon.height) // 2)
            PackArt.write(square, f"icons/{name}.webp")

    @staticmethod
    def cut_logo(painted: Image) -> None:
        box = PaintedSheet.bounds(PaintedSheet.key(painted))
        logo = PaintedSheet.cut(painted, box, PackArt.LOGO_WIDTH / (box[2] - box[0] + 1), around=True)
        PackArt.write(PaintedSheet.trimmed(logo), "logo.webp")

    @staticmethod
    def write(image: Image, name: str) -> None:
        target = PackArt.CONTENT / name
        target.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "image.png"
            image.write(source)
            subprocess.run(["cwebp", "-quiet", "-m", "6", "-q", "90", "-alpha_q", "100", str(source), "-o", str(target)], check=True)

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/cpp/marble-isles/tools/pack-art.py build/art".')
        paintings = Path(sys.argv[1])
        PackArt.cut_logo(Image.read(paintings / "logo.png"))
        PackArt.cut_icons(Image.read(paintings / "icons.png"))


if __name__ == "__main__":
    PackArt.main()
