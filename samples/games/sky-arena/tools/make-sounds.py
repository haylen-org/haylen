"""Makes the sounds of Haylen Aces as WAV files.

Every sound comes from waves and filtered noise of one seed, so the same script always gives the same files. Run it from the repository with `uv run samples/games/sky-arena/tools/make-sounds.py`.
"""

import wave
from pathlib import Path

import numpy


class Sounds:
    """Writes the guns, the engine, the wind and the bursts of the game."""

    RATE = 32000
    FOLDER = Path(__file__).resolve().parents[1] / "content" / "audio" / "effects"

    @classmethod
    def time(cls, seconds: float) -> numpy.ndarray:
        return numpy.arange(int(cls.RATE * seconds)) / cls.RATE

    @classmethod
    def noise(cls, seconds: float, low: float, high: float, seed: int = 7) -> numpy.ndarray:
        """Returns noise of the frequencies between two bounds, which repeats without a seam."""
        count = int(cls.RATE * seconds)
        spectrum = numpy.fft.rfft(numpy.random.default_rng(seed).normal(size=count))
        frequencies = numpy.fft.rfftfreq(count, 1 / cls.RATE)
        spectrum *= 1 / (1 + (low / numpy.maximum(frequencies, 1)) ** 4) / (1 + (frequencies / high) ** 4)
        samples = numpy.fft.irfft(spectrum, count)
        return samples / numpy.abs(samples).max()

    @classmethod
    def sweep(cls, time: numpy.ndarray, start: float, end: float, fall: float) -> numpy.ndarray:
        """Returns a wave whose frequency falls from one tone to another."""
        return numpy.sin(2 * numpy.pi * numpy.cumsum(end + (start - end) * numpy.exp(-time * fall)) / cls.RATE)

    @classmethod
    def shot(cls, turn: int) -> numpy.ndarray:
        """A short pop of a toy gun: a falling tone under a snap of noise."""
        time = cls.time(0.16)
        body = cls.sweep(time, 920 + turn * 60, 170, 46) * numpy.exp(-time * 30)
        snap = cls.noise(0.16, 1400, 7000, turn) * numpy.exp(-time * 75)
        return numpy.tanh((body * 1.1 + snap * 0.8) * 1.6)

    @classmethod
    def hit(cls, turn: int) -> numpy.ndarray:
        """A shot that strikes tin."""
        time = cls.time(0.22)
        tin = sum(numpy.sin(2 * numpy.pi * tone * (1 + turn * 0.06) * time) * numpy.exp(-time * fall) for tone, fall in ((1240, 26), (2090, 34), (3310, 48)))
        return tin * 0.5 + cls.noise(0.22, 900, 8000, 30 + turn) * numpy.exp(-time * 70)

    @classmethod
    def hurt(cls) -> numpy.ndarray:
        time = cls.time(0.3)
        return numpy.tanh(cls.sweep(time, 340, 90, 18) * numpy.exp(-time * 13) * 1.8 + cls.noise(0.3, 300, 3200, 41) * numpy.exp(-time * 26))

    @classmethod
    def blast(cls, turn: int) -> numpy.ndarray:
        """A round cartoon explosion: a deep thump, a burst of fire and a crackle that dies away."""
        time = cls.time(1.3)
        thump = cls.sweep(time, 190 - turn * 25, 38, 11) * numpy.exp(-time * 5)
        fire = cls.noise(1.3, 70, 1500 + turn * 400, 50 + turn) * numpy.minimum(time / 0.008, 1) * numpy.exp(-time * 4.6)
        sparks = numpy.random.default_rng(60 + turn).random(len(time)) > 0.9985
        crackle = numpy.convolve(sparks * numpy.exp(-time * 3), numpy.exp(-numpy.arange(160) / 22) * cls.noise(0.005, 900, 9000, 3), "same")
        return numpy.tanh((thump * 1.2 + fire * 1.3 + crackle * 0.7) * 1.5)

    @classmethod
    def splash(cls) -> numpy.ndarray:
        time = cls.time(0.9)
        burst = cls.noise(0.9, 300, 5200, 20) * numpy.minimum(time / 0.012, 1) * numpy.exp(-time * 6.5)
        return burst * 0.8 + cls.sweep(time, 240, 80, 14) * numpy.exp(-time * 9) * 0.5

    @classmethod
    def chime(cls, seconds: float, fall: float, tones: tuple[tuple[float, float], ...]) -> numpy.ndarray:
        """Returns tones that start one after another, each with a soft octave above it."""
        time = cls.time(seconds)
        total = numpy.zeros(len(time))
        for tone, start in tones:
            since = numpy.maximum(0, time - start)
            total += (numpy.sin(2 * numpy.pi * tone * since) + 0.3 * numpy.sin(4 * numpy.pi * tone * since)) * numpy.exp(-since * fall) * (time >= start) * numpy.minimum(since / 0.004, 1)
        return total

    @classmethod
    def pop(cls) -> numpy.ndarray:
        """A balloon that bursts and lets its air out."""
        time = cls.time(0.55)
        snap = cls.noise(0.55, 700, 9000, 71) * numpy.exp(-time * 60)
        air = cls.noise(0.55, 1800, 6000, 72) * numpy.exp(-time * 9) * 0.35
        return snap + air + cls.sweep(time, 520, 110, 40) * numpy.exp(-time * 24) * 0.8

    @classmethod
    def engine(cls) -> numpy.ndarray:
        """One second of a small propeller engine, whose tones all repeat within it."""
        time = cls.time(1)
        beats = sum(numpy.sin(2 * numpy.pi * tone * time + tone) / part for part, tone in enumerate((82, 164, 246, 328, 410, 574), 1))
        return numpy.tanh(beats * (0.8 + 0.2 * numpy.sin(2 * numpy.pi * 41 * time)) * 1.3) + cls.noise(1, 200, 1600, 80) * 0.22

    @classmethod
    def wind(cls) -> numpy.ndarray:
        """Two slow gusts of eight seconds that end where they began."""
        time = cls.time(8)
        gust = 0.6 + 0.4 * numpy.sin(2 * numpy.pi * time / 4)
        return cls.noise(8, 160, 700, 90) * gust + cls.noise(8, 900, 2600, 91) * gust**3 * 0.22

    @classmethod
    def eased(cls, samples: numpy.ndarray) -> numpy.ndarray:
        """Lets a sound start and end in silence within a few milliseconds, so it never clicks."""
        rise, fall = cls.RATE // 1000, cls.RATE // 60
        eased = samples.copy()
        eased[:rise] *= numpy.linspace(0, 1, rise)
        eased[-fall:] *= numpy.linspace(1, 0, fall)
        return eased

    @classmethod
    def write(cls, name: str, samples: numpy.ndarray, volume: float, loops: bool = False) -> None:
        samples = samples if loops else cls.eased(samples)
        levels = (samples / numpy.abs(samples).max() * volume * 32767).astype("<i2").tobytes()
        with wave.open(str(cls.FOLDER / f"{name}.wav"), "wb") as file:
            file.setnchannels(1)
            file.setsampwidth(2)
            file.setframerate(cls.RATE)
            file.writeframes(levels)

    @classmethod
    def main(cls) -> None:
        cls.FOLDER.mkdir(parents=True, exist_ok=True)
        for turn in range(3):
            cls.write(f"shot-{turn + 1}", cls.shot(turn), 0.6)
        for turn in range(2):
            cls.write(f"hit-{turn + 1}", cls.hit(turn), 0.6)
            cls.write(f"blast-{turn + 1}", cls.blast(turn), 0.9)
        cls.write("hurt", cls.hurt(), 0.8)
        cls.write("splash", cls.splash(), 0.8)
        cls.write("star", cls.chime(0.4, 13, ((1318.5, 0), (1760, 0.05))), 0.55)
        cls.write("power", cls.chime(0.7, 8, ((659.3, 0), (880, 0.07), (1318.5, 0.14))), 0.6)
        cls.write("rank", cls.chime(1.3, 5, ((523.3, 0), (659.3, 0.1), (784, 0.2), (1046.5, 0.32))), 0.65)
        cls.write("go", cls.chime(0.8, 7, ((784, 0), (1046.5, 0.12))), 0.65)
        cls.write("pop", cls.pop(), 0.8)
        cls.write("engine", cls.engine(), 0.5, loops=True)
        cls.write("wind", cls.wind(), 0.5, loops=True)


if __name__ == "__main__":
    Sounds.main()
