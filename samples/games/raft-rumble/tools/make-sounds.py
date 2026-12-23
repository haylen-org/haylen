"""Makes the sounds of the water, the stars and the sea as WAV files.

Every sound comes from sine waves and filtered noise of one seed, so the same script always gives the same files. Run it from the repository with `uv run samples/games/raft-rumble/tools/make-sounds.py`.
"""

import wave
from pathlib import Path

import numpy


class Sounds:
    """Writes the sounds of the game that no recording gives."""

    RATE = 22050
    SEED = 20
    FOLDER = Path(__file__).parent.parent / "content" / "audio" / "effects"

    @classmethod
    def time(cls, seconds: float) -> numpy.ndarray:
        return numpy.arange(int(cls.RATE * seconds)) / cls.RATE

    @classmethod
    def noise(cls, seconds: float, low: float, high: float) -> numpy.ndarray:
        """Returns noise of the frequencies between two bounds, which repeats without a seam."""
        count = int(cls.RATE * seconds)
        spectrum = numpy.fft.rfft(numpy.random.default_rng(cls.SEED).normal(size=count))
        frequencies = numpy.fft.rfftfreq(count, 1 / cls.RATE)
        spectrum *= 1 / (1 + (low / numpy.maximum(frequencies, 1)) ** 4) / (1 + (frequencies / high) ** 4)
        samples = numpy.fft.irfft(spectrum, count)
        return samples / numpy.abs(samples).max()

    @classmethod
    def splash(cls) -> numpy.ndarray:
        time = cls.time(0.9)
        burst = cls.noise(0.9, 300, 5000) * numpy.minimum(time / 0.01, 1) * numpy.exp(-time * 7)
        plunge = numpy.sin(2 * numpy.pi * numpy.cumsum(90 + 160 * numpy.exp(-time * 14)) / cls.RATE) * numpy.exp(-time * 9)
        bubbles = sum(
            numpy.sin(2 * numpy.pi * (380 + 90 * index + 900 * (time - start)) * time) * numpy.exp(-(time - start) * 45) * (time > start) for index, start in enumerate((0.28, 0.37, 0.43, 0.55))
        )
        return burst * 0.8 + plunge * 0.5 + bubbles * 0.12

    @classmethod
    def star(cls) -> numpy.ndarray:
        time = cls.time(0.5)
        return sum(numpy.sin(2 * numpy.pi * tone * (time - start)) * numpy.exp(-(time - start) * 11) * (time > start) for tone, start in ((1046.5, 0), (1318.5, 0.06), (1568, 0.12)))

    @classmethod
    def sea(cls) -> numpy.ndarray:
        """Two waves of eight seconds that end where they began."""
        time = cls.time(8)
        swell = 0.55 + 0.45 * numpy.sin(2 * numpy.pi * time / 4)
        return cls.noise(8, 120, 900) * swell + cls.noise(8, 1500, 5000) * swell**3 * 0.25

    @classmethod
    def write(cls, name: str, samples: numpy.ndarray, volume: float) -> None:
        levels = (samples / numpy.abs(samples).max() * volume * 32767).astype("<i2").tobytes()
        with wave.open(str(cls.FOLDER / f"{name}.wav"), "wb") as file:
            file.setnchannels(1)
            file.setsampwidth(2)
            file.setframerate(cls.RATE)
            file.writeframes(levels)

    @classmethod
    def main(cls) -> None:
        cls.write("splash", cls.splash(), 0.9)
        cls.write("star", cls.star(), 0.6)
        cls.write("sea", cls.sea(), 0.5)


if __name__ == "__main__":
    Sounds.main()
