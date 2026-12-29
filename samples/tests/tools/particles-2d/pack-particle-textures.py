"""Packs the particle pieces of the effect library into its three atlases and moves the frames of every effect file with them.

The pieces are the images painted for the library with the "codex" command line, following the style guide in the README of the test project, one 8-bit RGBA PNG per piece: every name of SMOOTH, SEQUENCES and PIXEL, where a sheet of frames is the pieces `<name>-1` to `<name>-<count>`. Run it from the repository with `uv run samples/tests/tools/particles-2d/pack-particle-textures.py <folder of the pieces>`. The tool writes `effects.png`, `sequences.png` and `pixel.png` with their atlas files into `content/particles-2d/library/textures/`, adds the premultiplied copy of the soft dot, draws the glow line, writes it and the sheet of the runes, which tests draw whole, as files of their own, and rewrites the `frames` of every effect file that draws from an atlas, which it finds through the atlas files it replaces. The same pieces always make the same files.
"""

import functools
import json
import math
import re
import sys
from pathlib import Path
from typing import ClassVar

from haylen_art.png_image import Image
from haylen_art.skyline_atlas import SkylineAtlas


class ParticleTextures:
    """Packs the pieces of the effect library into its atlases and moves the frames of the effect files with them."""

    CONTENT = Path(__file__).resolve().parents[2] / "content"
    TEXTURES = CONTENT / "particles-2d" / "library" / "textures"
    WIDTH: ClassVar[dict[str, int]] = {"effects": 2048, "sequences": 2048, "pixel": 128}
    GAP: ClassVar[dict[str, int]] = {"effects": 4, "sequences": 4, "pixel": 2}
    PREMULTIPLIED = ("soft-dot", "soft-dot-premultiplied")
    # Textures that tests draw whole, as the ribbon of a trail and the sheet that "frameGrid" cuts, stay files of their own. The glow line is drawn here, white with a bright core along the middle of its height that fades to both edges, the way a ribbon stretches it across its width.
    GLOW_LINE = "glow-line"
    GLOW_LINE_SIZE = (256, 64)
    RUNES = ("rune", 4)
    FRAMES = re.compile(r'"frames": (\[\s*\[.*?\]\s*\])', re.DOTALL)
    TEXTURE = re.compile(r'"texture": "([^"]+)"')
    # Every piece of an atlas with its count of frames.
    SMOOTH: ClassVar[dict[str, int]] = {
        "soft-dot": 1,
        "hard-dot": 1,
        "flare": 1,
        "flare-thin": 1,
        "star-4point": 1,
        "sparkle-cluster": 1,
        "flash-burst": 1,
        "impact-star": 1,
        "ring-thin": 1,
        "ring-thick": 1,
        "ring-blades": 1,
        "dot-ring": 1,
        "disc": 1,
        "orb": 1,
        "swirl": 1,
        "spiral": 1,
        "slash-arc": 1,
        "claws": 1,
        "spark-streak": 1,
        "rain-streak": 1,
        "light-beam": 1,
        "light-cone": 1,
        "electric-arc": 1,
        "bolt": 1,
        "star-5point": 1,
        "plus-sign": 1,
        "arrow": 1,
        "heart": 1,
        "skull": 1,
        "notes": 1,
        "shield": 1,
        "circle-hexagram": 1,
        "circle-star": 1,
        "circle-glyphs": 1,
        "circle-hooks": 1,
        "flame-soft": 1,
        "smoke-puff": 1,
        "smoke-curl": 1,
        "ember": 1,
        "splash": 1,
        "dust-cloud": 1,
        "shard": 1,
        "shard-broken": 1,
        "droplet": 1,
        "bubble": 1,
        "snowflake": 1,
        "feather": 1,
        "gem": 1,
        "confetti": 1,
        "coin": 2,
        "leaf": 4,
        "petal": 4,
        "sparkle": 4,
        "cloud": 4,
        "puff": 4,
        "debris": 4,
        "dust": 4,
        "smoke": 4,
        "flame": 4,
        "fireball": 4,
        "key": 1,
        "heart-red": 1,
        "star-gold": 1,
        "gem-cyan": 1,
        "brick": 2,
        "plank": 2,
        "casing": 1,
        "stone": 1,
        "ice-cube": 1,
        "slime": 1,
        "lava-blob": 1,
        "flag": 1,
        "bone": 1,
        "nut": 1,
    }
    # The animated sequences, whose frames play over the life of a particle, such as an explosion that billows and fades or a bolt that crackles.
    SEQUENCES: ClassVar[dict[str, int]] = {"explosion-burst": 6, "impact-burst": 6, "flame-loop": 8, "lightning-bolt": 4, "electric-beam": 4, "splash-crown": 6}
    PIXEL: ClassVar[dict[str, int]] = {
        "pixel-bolt": 4,
        "pixel-bubble": 1,
        "pixel-coin": 4,
        "pixel-dot": 4,
        "pixel-drop": 1,
        "pixel-explosion": 4,
        "pixel-flame": 4,
        "pixel-leaf": 4,
        "pixel-ring": 4,
        "pixel-smoke": 4,
        "pixel-spark": 1,
        "pixel-square": 1,
        "pixel-star": 4,
        "pixel-streak": 1,
    }

    @staticmethod
    def names(pieces: dict[str, int]) -> list[str]:
        return [name if count == 1 else f"{name}-{frame}" for name, count in pieces.items() for frame in range(1, count + 1)]

    @staticmethod
    def premultiply(image: Image) -> Image:
        result = Image(image.width, image.height, bytearray(image.pixels))
        for start in range(0, len(result.pixels), 4):
            alpha = result.pixels[start + 3]
            for channel in range(3):
                result.pixels[start + channel] = round(result.pixels[start + channel] * alpha / 255)
        return result

    @staticmethod
    def glow_line() -> Image:
        width, height = ParticleTextures.GLOW_LINE_SIZE
        image = Image.blank(width, height)
        for y in range(height):
            across = (y + 0.5) / height - 0.5
            alpha = 0.0 if abs(across) >= 0.48 else min(1.0, 0.62 * math.exp(-((across / 0.17) ** 2)) + 0.38 * math.exp(-((across / 0.05) ** 2)))
            row = bytes([255, 255, 255, round(alpha * 255)]) * width
            image.pixels[y * width * 4 : (y + 1) * width * 4] = row
        return image

    @staticmethod
    def previous(atlas: str) -> dict[tuple[int, ...], str]:
        """Returns the piece of every region of the atlas file that the tool replaces, or nothing for an atlas that does not exist yet."""
        path = ParticleTextures.TEXTURES / f"{atlas}.json"
        if not path.exists():
            return {}
        frames = json.loads(path.read_text(encoding="utf-8"))["frames"]
        return {(frame["frame"]["x"], frame["frame"]["y"], frame["frame"]["w"], frame["frame"]["h"]): name for name, frame in frames.items()}

    @staticmethod
    def document(atlas: str, regions: dict[str, list[int]], order: list[str]) -> str:
        """Writes the atlas file in the hash layout with one line per frame, in the order of the pieces."""
        frames = [f'        "{name}": {{"frame": {{"x": {x}, "y": {y}, "w": {w}, "h": {h}}}}}' for name in order for x, y, w, h in [regions[name]]]
        return '{\n    "frames": {\n' + ",\n".join(frames) + f'\n    }},\n    "meta": {{"image": "{atlas}.png"}}\n}}\n'

    @staticmethod
    def move_frames(atlas: str, before: dict[tuple[int, ...], str], regions: dict[str, list[int]]) -> None:
        """Rewrites the frames of every emitter of every effect file that draws from the atlas with the regions that its pieces have now, where the texture an emitter names comes before its frames."""
        for path in sorted((ParticleTextures.CONTENT / "particles-2d").rglob("*.particles2d")):
            text = path.read_text(encoding="utf-8")
            replace = functools.partial(ParticleTextures.moved, text, path, atlas, before, regions)
            path.write_text(ParticleTextures.FRAMES.sub(replace, text), encoding="utf-8")

    @staticmethod
    def moved(text: str, path: Path, atlas: str, before: dict[tuple[int, ...], str], regions: dict[str, list[int]], match: re.Match[str]) -> str:
        """Returns a match of the frames of an emitter of an effect file with the regions of the atlas that its pieces have now, or as it is when the emitter draws from another texture."""
        texture = None
        for found in ParticleTextures.TEXTURE.finditer(text, 0, match.start()):
            texture = found.group(1)
        if texture is None or (path.parent / texture).resolve() != (ParticleTextures.TEXTURES / f"{atlas}.png").resolve():
            return match.group(0)
        rects = []
        for rect in json.loads(match.group(1)):
            name = before.get(tuple(rect))
            if name not in regions:
                sys.exit(f'The effect file `{path}` draws the frame {rect} of "{atlas}.png", which is no piece of the atlas.')
            rects.append(regions[name])
        return '"frames": ' + json.dumps(rects, separators=(", ", ": "))

    @staticmethod
    def main() -> None:
        if len(sys.argv) != 2:
            sys.exit('Name the folder of the pieces, such as "uv run samples/tests/tools/particles-2d/pack-particle-textures.py pieces".')
        folder = Path(sys.argv[1])
        for atlas, pieces in (("effects", ParticleTextures.SMOOTH), ("sequences", ParticleTextures.SEQUENCES), ("pixel", ParticleTextures.PIXEL)):
            order = ParticleTextures.names(pieces)
            images = {name: Image.read(folder / f"{name}.png") for name in order}
            if atlas == "effects":
                images[ParticleTextures.PREMULTIPLIED[1]] = ParticleTextures.premultiply(images[ParticleTextures.PREMULTIPLIED[0]])
                order.insert(1, ParticleTextures.PREMULTIPLIED[1])
            image, regions = SkylineAtlas.pack(images, ParticleTextures.WIDTH[atlas], ParticleTextures.GAP[atlas])
            before = ParticleTextures.previous(atlas)
            Image.write(image, ParticleTextures.TEXTURES / f"{atlas}.png")
            (ParticleTextures.TEXTURES / f"{atlas}.json").write_text(ParticleTextures.document(atlas, regions, order), encoding="utf-8")
            ParticleTextures.move_frames(atlas, before, regions)

        Image.write(ParticleTextures.glow_line(), ParticleTextures.TEXTURES / f"{ParticleTextures.GLOW_LINE}.png")
        runes = [Image.read(folder / f"{ParticleTextures.RUNES[0]}-{frame}.png") for frame in range(1, ParticleTextures.RUNES[1] + 1)]
        sheet = Image.blank(sum(rune.width for rune in runes), runes[0].height)
        for index, rune in enumerate(runes):
            sheet.paste(rune, index * runes[0].width, 0)
        Image.write(sheet, ParticleTextures.TEXTURES / f"{ParticleTextures.RUNES[0]}-sheet.png")


if __name__ == "__main__":
    ParticleTextures.main()
