"""Synthesizes every sound of the island into `content/audio/`: the loops of the sea, the birds, the crickets, the rain and the earth under a hand, and what each thing says once.

Run it from the repository with `uv run --with numpy --with soundfile samples/xr/tabletop-island/tools/write-sounds.py`. The same run always writes the same files. A loop is made on a circle, so its end runs into its start without a seam.
"""

from pathlib import Path

import numpy as np
import soundfile


class IslandSounds:
    """Synthesizes and writes the sounds of the island."""

    AUDIO = Path(__file__).resolve().parents[1] / "content" / "audio"
    RATE = 44100

    @staticmethod
    def main() -> None:
        IslandSounds.write_loops()
        IslandSounds.write_hands()
        IslandSounds.write_voices()

    @staticmethod
    def time(duration: float) -> np.ndarray:
        return np.arange(round(duration * IslandSounds.RATE)) / IslandSounds.RATE

    @staticmethod
    def noise(duration: float, seed: int, low: float, high: float) -> np.ndarray:
        """Returns noise between two frequencies with a peak of about one, filtered on a circle."""
        count = round(duration * IslandSounds.RATE)
        spectrum = np.fft.rfft(np.random.default_rng(seed).standard_normal(count))
        frequencies = np.maximum(np.fft.rfftfreq(count, 1 / IslandSounds.RATE), 1.0)
        gain = 1 / np.sqrt((1 + (low / frequencies) ** 4) * (1 + (frequencies / high) ** 4))
        signal = np.fft.irfft(spectrum * gain, count)
        return signal / (3 * np.std(signal))

    @staticmethod
    def ring(duration: float, partials: list) -> np.ndarray:
        """Sums damped sines, each a frequency, a loudness and a decay in seconds."""
        t = IslandSounds.time(duration)
        return sum(loudness * np.sin(2 * np.pi * frequency * t) * np.exp(-t / decay) for frequency, loudness, decay in partials)

    @staticmethod
    def sweep(pitches: np.ndarray) -> np.ndarray:
        """Returns a sine whose pitch follows the values, one for each sample."""
        return np.sin(2 * np.pi * np.cumsum(pitches) / IslandSounds.RATE)

    @staticmethod
    def bell(duration: float, attack: float, decay: float) -> np.ndarray:
        """Returns the envelope that rises within the attack and then fades."""
        t = IslandSounds.time(duration)
        return np.minimum(t / attack, 1.0) * np.exp(-np.maximum(t - attack, 0.0) / decay)

    @staticmethod
    def mix(target: np.ndarray, signal: np.ndarray, start: float, loudness: float) -> None:
        """Adds a sound into a longer one, whose end wraps around to its start."""
        places = (np.arange(len(signal)) + round(start * IslandSounds.RATE)) % len(target)
        np.add.at(target, places, signal * loudness)

    @staticmethod
    def write(name: str, signal: np.ndarray, peak: float, loops: bool = False) -> None:
        """Writes a sound at its peak, and ends one that plays once in silence."""
        result = signal * peak / np.max(np.abs(signal))
        if not loops:
            fade = min(len(result) // 4, round(0.03 * IslandSounds.RATE))
            result[-fade:] *= np.linspace(1, 0, fade)
        path = IslandSounds.AUDIO / f"{name}.ogg"
        path.parent.mkdir(parents=True, exist_ok=True)
        soundfile.write(path, result, IslandSounds.RATE, format="OGG", subtype="VORBIS")
        print(f"Wrote `{name}.ogg` with {path.stat().st_size} bytes.")

    @staticmethod
    def write_loops() -> None:
        t = IslandSounds.time(12.0)
        surge = 0.55 + 0.30 * np.sin(2 * np.pi * t / 6.0) + 0.15 * np.sin(2 * np.pi * t / 4.0 + 1.0)
        IslandSounds.write("sea", IslandSounds.noise(12.0, 1, 120, 700) * surge + IslandSounds.noise(12.0, 2, 1500, 5000) * 0.25 * surge**3, 0.6, loops=True)

        birds = IslandSounds.noise(12.0, 3, 300, 1200) * 0.012
        chance = np.random.default_rng(5)
        for start in np.sort(chance.uniform(0, 12, 11)):
            IslandSounds.add_song(birds, start, chance)
        IslandSounds.write("birds", birds, 0.45, loops=True)

        crickets = IslandSounds.noise(8.0, 6, 200, 900) * 0.02
        for voice, (pitch, pace, first) in enumerate(((4300, 0.8, 0.0), (4750, 1.0, 0.35), (3900, 1.6, 0.6))):
            for step in range(round(8.0 / pace)):
                for pulse in range(3):
                    chirp = np.sin(2 * np.pi * pitch * IslandSounds.time(0.035)) * np.hanning(round(0.035 * IslandSounds.RATE))
                    IslandSounds.mix(crickets, chirp, first + step * pace + pulse * 0.05, 0.5 - 0.12 * voice)
        IslandSounds.write("crickets", crickets, 0.35, loops=True)

        rain = IslandSounds.noise(6.0, 7, 900, 6000) * 0.5
        drops = np.random.default_rng(8)
        for start in drops.uniform(0, 6, 420):
            pitch = drops.uniform(1400, 3800)
            IslandSounds.mix(rain, IslandSounds.ring(0.03, [(pitch, 1.0, 0.005)]), start, drops.uniform(0.1, 0.5))
        IslandSounds.write("rain", rain, 0.55, loops=True)

        grains = IslandSounds.noise(3.0, 9, 90, 420)
        gravel = np.random.default_rng(10)
        for start in gravel.uniform(0, 3, 160):
            IslandSounds.mix(grains, IslandSounds.ring(0.05, [(gravel.uniform(180, 620), 1.0, 0.012)]), start, gravel.uniform(0.1, 0.45))
        IslandSounds.write("earth", grains, 0.6, loops=True)

    @staticmethod
    def add_song(target: np.ndarray, start: float, chance: np.random.Generator) -> None:
        """Adds a short song of a few notes that slide up or down."""
        pitch = chance.uniform(2300, 3600)
        for note in range(chance.integers(2, 6)):
            length = chance.uniform(0.05, 0.12)
            count = round(length * IslandSounds.RATE)
            slide = np.linspace(pitch, pitch * chance.uniform(0.82, 1.25), count)
            IslandSounds.mix(target, IslandSounds.sweep(slide) * np.hanning(count), start + note * 0.13, chance.uniform(0.25, 0.7))

    @staticmethod
    def write_hands() -> None:
        IslandSounds.write("grab", IslandSounds.ring(0.18, [(150, 1.0, 0.05), (230, 0.4, 0.03)]) + IslandSounds.noise(0.18, 11, 200, 900) * IslandSounds.bell(0.18, 0.005, 0.03) * 0.5, 0.6)
        IslandSounds.write("seed", IslandSounds.ring(0.16, [(1150, 1.0, 0.02), (1900, 0.5, 0.012)]), 0.4)
        count = round(0.24 * IslandSounds.RATE)
        rise = np.linspace(0, 1, count)
        IslandSounds.write("sow", IslandSounds.sweep(260 + 560 * rise**2) * IslandSounds.bell(0.24, 0.02, 0.07), 0.55)
        IslandSounds.write("lift", IslandSounds.sweep(420 + 380 * rise) * IslandSounds.bell(0.24, 0.02, 0.07), 0.45)
        IslandSounds.write("drop", IslandSounds.sweep(360 - 230 * rise) * IslandSounds.bell(0.24, 0.005, 0.06), 0.55)
        IslandSounds.write("splash", IslandSounds.noise(0.5, 12, 500, 3800) * IslandSounds.bell(0.5, 0.01, 0.12) + 0.3 * IslandSounds.ring(0.5, [(520, 1.0, 0.05)]), 0.5)
        knocks = np.zeros(round(0.7 * IslandSounds.RATE))
        for index, pitch in enumerate((330, 392, 330, 494)):
            IslandSounds.mix(knocks, IslandSounds.ring(0.16, [(pitch, 1.0, 0.04), (pitch * 2.76, 0.35, 0.015)]), index * 0.13, 0.8)
        IslandSounds.write("build", knocks, 0.6)
        welcome = np.zeros(round(1.8 * IslandSounds.RATE))
        for index, pitch in enumerate((523.3, 659.3, 784.0, 1046.5)):
            IslandSounds.mix(welcome, IslandSounds.ring(1.2, [(pitch, 1.0, 0.35), (pitch * 2, 0.35, 0.2), (pitch * 3.01, 0.12, 0.1)]), index * 0.11, 0.6)
        IslandSounds.write("welcome", welcome, 0.5)

    @staticmethod
    def write_voices() -> None:
        t = IslandSounds.time(0.62)
        pitch = 430 - 70 * t / 0.62 + 26 * np.sin(2 * np.pi * 11 * t)
        phase = np.cumsum(pitch) / IslandSounds.RATE
        bleat = sum(np.sin(2 * np.pi * phase * harmonic) * loud for harmonic, loud in ((1, 0.6), (2, 1.0), (3, 0.8), (4, 0.45), (5, 0.25)))
        IslandSounds.write("sheep", bleat * IslandSounds.bell(0.62, 0.05, 0.28) * (0.75 + 0.25 * np.sin(2 * np.pi * 11 * t)), 0.5)
        quacks = np.zeros(round(0.5 * IslandSounds.RATE))
        for index in range(2):
            t = IslandSounds.time(0.16)
            phase = np.cumsum(520 - 900 * t) / IslandSounds.RATE
            quack = sum(np.sin(2 * np.pi * phase * harmonic) / harmonic**0.6 for harmonic in range(1, 8))
            IslandSounds.mix(quacks, quack * IslandSounds.bell(0.16, 0.012, 0.05), index * 0.21, 0.8)
        IslandSounds.write("duck", quacks, 0.45)
        IslandSounds.write("spout", IslandSounds.noise(0.9, 13, 400, 2600) * IslandSounds.bell(0.9, 0.08, 0.22), 0.45)


if __name__ == "__main__":
    IslandSounds.main()
