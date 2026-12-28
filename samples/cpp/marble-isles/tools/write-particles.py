"""Draws the four small pictures of the particles into `content/effects/`: a soft spark, a puff of dust, a star and a streak of wind. Run it from the repository with `uv run samples/cpp/marble-isles/tools/write-particles.py`. The same run always writes the same files."""

import math
from pathlib import Path

from haylen_art.png_image import Image


class WriteParticles:
    """Draws white shapes whose alpha fades over about a pixel, which the effects tint."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "effects"
    SIZE = 64

    @staticmethod
    def draw(name: str, width: int, height: int, cover) -> None:
        """Writes a picture whose alpha is `cover(x, y)`, with both from -1 to 1."""
        image = Image.blank(width, height)
        for y in range(height):
            for x in range(width):
                share = cover((x + 0.5) / width * 2 - 1, (y + 0.5) / height * 2 - 1)
                start = (y * width + x) * 4
                image.pixels[start : start + 4] = bytes((255, 255, 255, round(255 * min(max(share, 0.0), 1.0))))
        image.write(WriteParticles.FOLDER / name)

    @staticmethod
    def spark(x: float, y: float) -> float:
        reach = math.hypot(x, y)
        return max(1.0 - reach, 0.0) ** 2.2 * 1.6 + max(1.0 - reach * 2.6, 0.0)

    @staticmethod
    def puff(x: float, y: float) -> float:
        reach = math.hypot(x, y) * (1.0 + 0.07 * math.sin(6 * math.atan2(y, x)))
        return (0.92 - reach) * 5.0

    @staticmethod
    def star(x: float, y: float) -> float:
        angle = math.atan2(x, -y)
        step = math.tau / 5
        turned = abs((angle + step / 2) % step - step / 2)
        reach = math.hypot(x, y)
        across, along = reach * math.sin(turned), reach * math.cos(turned)
        inner = (0.44 * math.sin(step / 2), 0.44 * math.cos(step / 2))
        edge = (inner[0], inner[1] - 0.90)
        distance = (edge[0] * (along - 0.90) - edge[1] * across) / math.hypot(*edge)
        return 0.5 - distance * WriteParticles.SIZE / 2 * 0.8

    @staticmethod
    def streak(x: float, y: float) -> float:
        return max(1.0 - x * x, 0.0) ** 1.5 * max(1.0 - y * y, 0.0)

    @staticmethod
    def main() -> None:
        size = WriteParticles.SIZE
        WriteParticles.draw("spark.png", size, size, WriteParticles.spark)
        WriteParticles.draw("puff.png", size, size, WriteParticles.puff)
        WriteParticles.draw("star.png", size, size, WriteParticles.star)
        WriteParticles.draw("streak.png", 32, 32, WriteParticles.streak)


if __name__ == "__main__":
    WriteParticles.main()
