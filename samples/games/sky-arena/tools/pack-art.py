"""Cuts the paintings of Haylen Aces into the images of the game.

The paintings are made with the "codex" command line and its `$imagegen` skill on flat magenta, in the style of the README of the sample. Run it from the repository with `uv run samples/games/sky-arena/tools/pack-art.py <folder of the paintings>`. It writes the islands, the sea, the clouds and the logo as images of their own and packs everything that flies, floats or bursts into the one atlas `content/art/sky.png`, so the sprites of the sky draw together. It writes WebP images with the "cwebp" command.
"""

import json
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import ClassVar

import numpy
from painted_map import PaintedMap

from haylen_art.painted_sheet import PaintedSheet
from haylen_art.png_image import Image
from haylen_art.skyline_atlas import SkylineAtlas


class ArtPacker:
    """Cuts every painting and writes the images of the game."""

    CONTENT = Path(__file__).resolve().parents[1] / "content"
    LIVERIES = ("comet", "admiral", "bumble", "swallow", "plum", "heron")
    # The places of the planes in the painting of the fleet, as left, top, width and height.
    FLEET: ClassVar[list[tuple[int, int, int, int]]] = [(80, 24, 400, 456), (545, 18, 400, 468), (1040, 24, 400, 456), (72, 528, 408, 432), (515, 505, 445, 476), (1026, 498, 420, 490)]
    # The pixels from the nose to the tail in the atlas, and the square around each frame, whose middle is the middle of the plane.
    PLANE_LENGTH = 214
    PLANE_CELL = 268
    # The alpha under which a keyed pixel is background, and the pixels beside the background that mix with it.
    BACKGROUND = 24
    RIM = 3
    ISLANDS: ClassVar[dict[str, str]] = {
        "island-1": "crescent",
        "island-2": "volcano",
        "island-3": "village",
        "island-4": "atoll",
        "island-5": "ruins",
        "island-6": "farms",
        "island-7": "camp",
        "island-base-1": "base-red",
        "island-base-2": "base-blue",
    }
    # The sheets whose pieces lie in even cells, with their columns and rows, their scale in the atlas and the names of the pieces in reading order. A piece without a name stays out.
    SHEETS: ClassVar[dict[str, tuple[int, int, float, list[str | None]]]] = {
        "loot": (3, 2, 0.44, ["star", "wrench", "fan", "rapid", "shield", "balloon"]),
        "sparks": (4, 2, 0.5, ["shot", "shot-red", "flash", "spark", "puff", "smoke", "splash", "scrap"]),
        "boats": (3, 2, 0.75, ["freighter", "sailboat", "tug", None, None, "yacht"]),
        "whales": (1, 2, 0.5, ["whale", "ray"]),
    }
    ISLETS = ("palm", "rocks", "meadow", "reef", "wreck", "bridge", "nests", "mark")
    ICON_SIZE = 128
    ICONS = ("fire", "boost", "leave", "crown", "heart", "fuel")
    BLAST_SCALE = 0.72
    ATLAS_WIDTH = 2048
    GAP = 4

    def __init__(self, paintings: Path) -> None:
        self.paintings = paintings
        self.pieces: dict[str, Image] = {}

    def read(self, name: str) -> Image:
        return Image.read(self.paintings / f"{name}.png")

    def pack(self) -> None:
        for index, livery in enumerate(ArtPacker.LIVERIES):
            self.cut_plane(index, livery)
        for sheet, (columns, rows, scale, names) in ArtPacker.SHEETS.items():
            for name, cell in zip(names, ArtPacker.cells(self.read(sheet), columns, rows), strict=True):
                if name:
                    self.pieces[name] = ArtPacker.shrunk(PaintedSheet.trimmed(ArtPacker.keyed_piece(cell) if sheet == "loot" else PaintedSheet.key(cell)), scale)
        self.cut_islets()
        self.cut_blasts()
        self.write_atlas()

        for painting, island in ArtPacker.ISLANDS.items():
            ArtPacker.write_webp(PaintedSheet.trimmed(PaintedMap.key(self.read(painting))), f"map/{island}.webp")
        ArtPacker.write_webp(self.read("sea"), "map/sea.webp")
        self.write_clouds()
        ArtPacker.write_webp(ArtPacker.shrunk(PaintedSheet.trimmed(PaintedSheet.key(self.read("logo"))), 0.66), "ui/logo.webp")
        for name, cell in zip(ArtPacker.ICONS, ArtPacker.cells(self.read("icons"), 3, 2), strict=True):
            icon = PaintedSheet.trimmed(PaintedSheet.key(cell))
            small = ArtPacker.shrunk(icon, (ArtPacker.ICON_SIZE - 4) / max(icon.width, icon.height))
            ArtPacker.centered(small, ArtPacker.ICON_SIZE).write(ArtPacker.CONTENT / "ui" / "icons" / f"{name}.png")

    @staticmethod
    def cells(painted: Image, columns: int, rows: int) -> list[Image]:
        width, height = painted.width // columns, painted.height // rows
        return [painted.crop(index % columns * width, index // columns * height, width, height) for index in range(columns * rows)]

    def cut_plane(self, index: int, livery: str) -> None:
        """Cuts the level frame out of the fleet, which the hangar shows too, and the two frames that roll toward the right wing. The other side of a roll is the mirror image, which the game draws."""
        level = ArtPacker.mirrored(ArtPacker.keyed_piece(self.read("fleet").crop(*ArtPacker.FLEET[index])))
        ArtPacker.write_webp(PaintedSheet.trimmed(level), f"ui/planes/{livery}.webp")
        self.pieces[f"{livery}-1"] = ArtPacker.plane_frame(level)
        for turn, roll in enumerate(ArtPacker.cells(self.read(f"bank-{index + 1}"), 2, 1)):
            self.pieces[f"{livery}-{turn + 2}"] = ArtPacker.plane_frame(ArtPacker.matched(ArtPacker.keyed_piece(roll), level))

    @staticmethod
    def keyed_piece(painted: Image) -> Image:
        """Keys a piece whose own purple is close to magenta: only the pixels beside the pure magenta of the background lose their share of it."""
        left, top, right, bottom = PaintedSheet.bounds(PaintedSheet.key(painted))
        piece = painted.crop(left - 6, top - 6, right - left + 13, bottom - top + 13)
        keyed = ArtPacker.pixels(PaintedSheet.key(piece))
        inside = PaintedMap.depth(keyed[:, :, 3] > ArtPacker.BACKGROUND, ArtPacker.RIM + 1) > ArtPacker.RIM
        return ArtPacker.image(numpy.where(inside[:, :, None], ArtPacker.pixels(piece), keyed))

    @staticmethod
    def pixels(image: Image) -> numpy.ndarray:
        return numpy.frombuffer(bytes(image.pixels), numpy.uint8).reshape(image.height, image.width, 4)

    @staticmethod
    def image(pixels: numpy.ndarray) -> Image:
        return Image(pixels.shape[1], pixels.shape[0], bytearray(numpy.rint(pixels).clip(0, 255).astype(numpy.uint8).tobytes()))

    @staticmethod
    def mirrored(level: Image) -> Image:
        """Copies the upper half of a plane onto its lower half, since a light from one side would turn with the plane."""
        half = ArtPacker.pixels(level)[: ArtPacker.axis(level)]
        return ArtPacker.image(numpy.concatenate([half, half[::-1]]))

    @staticmethod
    def matched(roll: Image, level: Image) -> Image:
        """Gives a rolled plane the colors of the level one, which another painting shows a little lighter or darker, so a plane keeps its color as it rolls."""
        pixels = ArtPacker.pixels(roll).astype(numpy.float64)
        body = ArtPacker.body_color(pixels)
        gain = ArtPacker.body_color(ArtPacker.pixels(level)) / body
        colors = pixels[:, :, :3]
        likeness = colors @ body / numpy.maximum(numpy.linalg.norm(colors, axis=2) * numpy.linalg.norm(body), 1)
        share = numpy.clip((likeness - 0.9) / 0.08, 0, 1)[:, :, None]
        pixels[:, :, :3] = colors * (1 + (gain - 1) * share)
        return ArtPacker.image(pixels)

    @staticmethod
    def body_color(pixels: numpy.ndarray) -> numpy.ndarray:
        """Returns the middle color of the strong colors of a plane, without its outline, its white marks and its glass."""
        colors = pixels[pixels[:, :, 3] == 255][:, :3].astype(numpy.float64)
        strong = (colors.max(axis=1) > 120) & (colors.max(axis=1) - colors.min(axis=1) > 110)
        return numpy.maximum(numpy.median(colors[strong], axis=0), 24)

    @staticmethod
    def axis(keyed: Image) -> int:
        """Returns the row of the nose, which is the middle of the pixels at the right end of a plane."""
        shown = ArtPacker.pixels(keyed)[:, :, 3] > PaintedSheet.VISIBLE
        nose = numpy.flatnonzero(shown.any(axis=0))[-1]
        rows = numpy.flatnonzero(shown[:, nose - 8 : nose + 1].any(axis=1))
        return round((rows[0] + rows[-1] + 1) / 2)

    @staticmethod
    def shrunk(image: Image, factor: float) -> Image:
        """Shrinks a keyed image by the mean of the pixels that each new one covers, weighed by their alpha, so no edge takes the color of what is transparent."""
        pixels = ArtPacker.pixels(image).astype(numpy.float64)
        pixels[:, :, :3] *= pixels[:, :, 3:] / 255
        for axis in range(2):
            pixels = numpy.moveaxis(numpy.tensordot(ArtPacker.shares(pixels.shape[axis], factor), pixels, (1, axis)), 0, axis)
        pixels[:, :, :3] /= numpy.maximum(pixels[:, :, 3:] / 255, 1 / 255)
        return ArtPacker.image(pixels)

    @staticmethod
    def shares(length: int, factor: float) -> numpy.ndarray:
        """Returns how much of each old pixel every new one takes along one side of an image."""
        count = max(1, round(length * factor))
        edges = numpy.arange(count + 1)[:, None] * length / count
        covered = numpy.clip(edges, numpy.arange(length), numpy.arange(1, length + 1)) - numpy.arange(length)
        shares = numpy.diff(covered, axis=0)
        return shares / shares.sum(axis=1, keepdims=True)

    @staticmethod
    def plane_frame(plane: Image) -> Image:
        left, _, right, _ = PaintedSheet.bounds(plane)
        small = ArtPacker.shrunk(plane, ArtPacker.PLANE_LENGTH / (right - left + 1))
        left, _, right, _ = PaintedSheet.bounds(small)
        cell, half = Image.blank(ArtPacker.PLANE_CELL, ArtPacker.PLANE_CELL), ArtPacker.PLANE_CELL // 2
        ArtPacker.place(cell, small, half - (left + right + 1) // 2, half - ArtPacker.axis(small))
        return cell

    @staticmethod
    def place(target: Image, source: Image, left: int, top: int) -> None:
        """Pastes the part of an image that shows, at a place that may lie outside the target as long as the part does not."""
        first, upper, last, lower = PaintedSheet.bounds(source, 0)
        target.paste(source.crop(first, upper, last - first + 1, lower - upper + 1), left + first, top + upper)

    @staticmethod
    def centered(image: Image, size: int) -> Image:
        cell = Image.blank(size, size)
        left, top, right, bottom = PaintedSheet.bounds(image, 0)
        cell.paste(image.crop(left, top, right - left + 1, bottom - top + 1), (size - (right - left + 1)) // 2, (size - (bottom - top + 1)) // 2)
        return cell

    def cut_islets(self) -> None:
        """Cuts the islets by their parts, since some of them reach past the cells of their sheet."""
        painted, margin = self.read("islets"), 4
        for name, (left, top, right, bottom) in zip(ArtPacker.ISLETS, PaintedSheet.parts(PaintedSheet.key(painted)), strict=True):
            piece = painted.crop(left - margin, top - margin, right - left + margin * 2, bottom - top + margin * 2)
            self.pieces[name] = PaintedSheet.trimmed(PaintedMap.key(piece))

    def cut_blasts(self) -> None:
        """Cuts the frames of the explosion by the cells of their sheet, so every frame keeps its middle."""
        for index, frame in enumerate(ArtPacker.cells(self.read("blasts"), 4, 2)):
            keyed = ArtPacker.shrunk(PaintedSheet.key(frame), ArtPacker.BLAST_SCALE)
            left, top, right, bottom = PaintedSheet.bounds(keyed, 0)
            half = max(keyed.width // 2 - left, right + 1 - keyed.width // 2, keyed.height // 2 - top, bottom + 1 - keyed.height // 2)
            cell = Image.blank(half * 2, half * 2)
            ArtPacker.place(cell, keyed, half - keyed.width // 2, half - keyed.height // 2)
            self.pieces[f"blast-{index + 1}"] = cell

    def write_atlas(self) -> None:
        atlas, regions = SkylineAtlas.pack(self.pieces, ArtPacker.ATLAS_WIDTH, ArtPacker.GAP)
        (ArtPacker.CONTENT / "art").mkdir(parents=True, exist_ok=True)
        atlas.write(ArtPacker.CONTENT / "art" / "sky.png")
        frames = ",\n        ".join(f'"{name}": {json.dumps({"frame": dict(zip("xywh", regions[name], strict=True))})}' for name in self.pieces)
        size = json.dumps({"w": atlas.width, "h": atlas.height})
        document = f'{{\n    "frames": {{\n        {frames}\n    }},\n    "meta": {{"image": "sky.png", "size": {size}}}\n}}\n'
        (ArtPacker.CONTENT / "art" / "sky.json").write_text(document, encoding="utf-8")

    def write_clouds(self) -> None:
        painted = self.read("clouds")
        for index, box in enumerate(PaintedSheet.parts(PaintedSheet.key(painted))):
            ArtPacker.write_webp(PaintedSheet.trimmed(PaintedSheet.cut(painted, box, 1.0)), f"map/cloud-{index + 1}.webp")

    @staticmethod
    def write_webp(image: Image, name: str) -> None:
        target = ArtPacker.CONTENT / name
        target.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "image.png"
            image.write(source)
            subprocess.run(["cwebp", "-quiet", "-m", "6", "-q", "90", "-alpha_q", "100", str(source), "-o", str(target)], check=True)

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the paintings, such as "uv run samples/games/sky-arena/tools/pack-art.py build/art".')
        ArtPacker(Path(sys.argv[1])).pack()


if __name__ == "__main__":
    ArtPacker.main()
