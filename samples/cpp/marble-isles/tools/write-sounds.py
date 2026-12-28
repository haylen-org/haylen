"""Synthesizes every sound of the game into `content/audio/`: the effects, the rolling of the marble and the two pieces of music.

Run it from the repository with `uv run --with numpy --with soundfile samples/cpp/marble-isles/tools/write-sounds.py`. The same run always writes the same files. A loop is made on a circle, where the tail of its last note rings into its first one, so it repeats without a seam.
"""

from pathlib import Path

import numpy as np
import soundfile


class WriteSounds:
    """Synthesizes and writes the sounds of the game, most of them struck glass and wood."""

    AUDIO = Path(__file__).resolve().parents[1] / "content" / "audio"
    RATE = 44100

    @staticmethod
    def time(duration: float) -> np.ndarray:
        return np.arange(round(duration * WriteSounds.RATE)) / WriteSounds.RATE

    @staticmethod
    def noise(duration: float, seed: int, low: float, high: float) -> np.ndarray:
        """Returns noise between two frequencies with a peak of about one. It is filtered on a circle, so its end runs into its start."""
        count = round(duration * WriteSounds.RATE)
        spectrum = np.fft.rfft(np.random.default_rng(seed).standard_normal(count))
        frequencies = np.maximum(np.fft.rfftfreq(count, 1 / WriteSounds.RATE), 1.0)
        signal = np.fft.irfft(spectrum / np.sqrt((1 + (low / frequencies) ** 4) * (1 + (frequencies / high) ** 4)), count)
        return signal / (3 * np.std(signal))

    @staticmethod
    def ring(duration: float, partials: list) -> np.ndarray:
        """Sums damped sines, each a frequency, a loudness and a decay in seconds, the way struck glass or wood rings."""
        t = WriteSounds.time(duration)
        return sum(loudness * np.sin(2 * np.pi * frequency * t) * np.exp(-t / decay) for frequency, loudness, decay in partials)

    @staticmethod
    def glide(duration: float, start: float, end: float, decay: float) -> np.ndarray:
        """Returns a sine that glides from one pitch to another while it fades."""
        t = WriteSounds.time(duration)
        pitch = end + (start - end) * np.exp(-t / (duration / 4))
        return np.sin(2 * np.pi * np.cumsum(pitch) / WriteSounds.RATE) * np.exp(-t / decay)

    @staticmethod
    def swell(duration: float, attack: float, decay: float) -> np.ndarray:
        """Returns the envelope that rises within the attack and then fades."""
        t = WriteSounds.time(duration)
        return np.minimum(t / attack, 1.0) * np.exp(-np.maximum(t - attack, 0.0) / decay)

    @staticmethod
    def mix(target: np.ndarray, signal: np.ndarray, start: float, loudness: float) -> None:
        """Adds a sound into a longer one, whose end wraps around to its start."""
        places = (np.arange(len(signal)) + round(start * WriteSounds.RATE)) % len(target)
        np.add.at(target, places, signal * loudness)

    @staticmethod
    def finish(signal: np.ndarray, peak: float) -> np.ndarray:
        """Sets the peak of an effect and ends it in silence."""
        fade = min(len(signal) // 4, round(0.03 * WriteSounds.RATE))
        result = signal.copy()
        result[-fade:] *= np.linspace(1, 0, fade)
        return result * peak / np.max(np.abs(result))

    @staticmethod
    def write(name: str, *channels: np.ndarray) -> None:
        path = WriteSounds.AUDIO / f"{name}.ogg"
        soundfile.write(path, np.stack(channels, axis=1), WriteSounds.RATE, format="OGG", subtype="VORBIS")
        print(f"Wrote `{name}.ogg` with {path.stat().st_size} bytes.")

    @staticmethod
    def pitch(note: int) -> float:
        """Returns the frequency of a note of MIDI."""
        return 440.0 * 2 ** ((note - 69) / 12)

    @staticmethod
    def glass(pitch: float, duration: float, decay: float) -> np.ndarray:
        """Returns a note of a glass bar: a round tone whose high partials die at once."""
        t = WriteSounds.time(duration)
        tone = WriteSounds.ring(duration, [(pitch, 1.0, decay), (pitch * 2.76, 0.22, decay * 0.35), (pitch * 5.40, 0.10, decay * 0.12)])
        return tone * np.minimum(t / 0.002, 1.0)

    @staticmethod
    def chime(notes: tuple, step: float, decay: float, peak: float) -> np.ndarray:
        """Returns notes of glass that follow each other and ring on together."""
        piece = np.zeros(round((step * len(notes) + decay * 3) * WriteSounds.RATE))
        for index, note in enumerate(notes):
            WriteSounds.mix(piece, WriteSounds.glass(WriteSounds.pitch(note), decay * 2.6, decay), step * index, 1.0)
        return WriteSounds.finish(piece, peak)

    @staticmethod
    def write_effects() -> None:
        sounds = WriteSounds
        sounds.write("press", sounds.finish(sounds.ring(0.14, [(740, 1.0, 0.022), (1480, 0.35, 0.012), (320, 0.4, 0.02)]), 0.45))
        sounds.write("coin", sounds.chime((86, 91), 0.055, 0.13, 0.42))
        sounds.write("star", sounds.chime((79, 83, 86, 91), 0.045, 0.22, 0.5))
        sounds.write("checkpoint", sounds.chime((74, 78, 81, 86), 0.085, 0.28, 0.55))
        sounds.write("finish", sounds.chime((62, 69, 74, 78, 81, 86, 90, 93), 0.095, 0.55, 0.65))

        hop = sounds.glide(0.22, 260, 620, 0.07) + 0.18 * sounds.noise(0.22, 5, 700, 4000) * sounds.swell(0.22, 0.01, 0.04)
        sounds.write("hop", sounds.finish(hop, 0.4))
        land = sounds.ring(0.28, [(140, 1.0, 0.05), (392, 0.5, 0.035), (1180, 0.35, 0.02), (2650, 0.15, 0.010)])
        sounds.write("land", sounds.finish(land + 0.12 * sounds.noise(0.28, 7, 200, 1800) * sounds.swell(0.28, 0.002, 0.025), 0.6))

        t = sounds.time(0.5)
        spring = np.sin(2 * np.pi * np.cumsum(190 + 210 * np.exp(-t / 0.05) + 26 * np.sin(2 * np.pi * 19 * t) * np.exp(-t / 0.16)) / sounds.RATE) * np.exp(-t / 0.13)
        sounds.write("bump", sounds.finish(spring + 0.4 * sounds.ring(0.5, [(96, 1.0, 0.07)]), 0.65))
        fall = sounds.glide(0.9, 980, 170, 0.34) * (1 + 0.25 * np.sin(2 * np.pi * 9 * sounds.time(0.9)))
        sounds.write("fall", sounds.finish(fall + 0.16 * sounds.noise(0.9, 9, 300, 2600) * np.sin(np.pi * sounds.time(0.9) / 0.9), 0.45))

    @staticmethod
    def write_rolling() -> None:
        """Writes the marble on the ground: a low rumble with small clicks of glass that never settle into a rhythm."""
        length = 3.0
        rumble = 0.55 * WriteSounds.noise(length, 21, 70, 380) + 0.16 * WriteSounds.noise(length, 22, 900, 3200)
        chance = np.random.default_rng(23)
        for _ in range(64):
            pitch = float(chance.uniform(900, 2100))
            WriteSounds.mix(rumble, WriteSounds.ring(0.05, [(pitch, 1.0, 0.008), (pitch * 2.7, 0.4, 0.004)]), float(chance.uniform(0, length)), float(chance.uniform(0.03, 0.14)))
        WriteSounds.write("roll", 0.6 * rumble / np.max(np.abs(rumble)))

    @staticmethod
    def pad(note: int, duration: float) -> np.ndarray:
        """Returns a soft held tone of three voices that drift apart."""
        t = WriteSounds.time(duration)
        envelope = np.minimum(t / 0.5, 1.0) * np.minimum((duration - t) / 0.5, 1.0)
        pitch = WriteSounds.pitch(note)
        return sum(np.sin(2 * np.pi * pitch * drift * t) + 0.16 * np.sin(4 * np.pi * pitch * drift * t) for drift in (0.9972, 1.0, 1.0028)) * envelope / 3

    @staticmethod
    def shaker(seed: int, decay: float) -> np.ndarray:
        return WriteSounds.noise(0.12, seed, 5200, 11000) * WriteSounds.swell(0.12, 0.004, decay)

    @staticmethod
    def write_music(name: str, beat: float, chords: list, melody: list, drive: float) -> None:
        """Writes a piece that repeats: a pad and a bass for the chord of each bar, a broken chord of glass in eighths, a shaker as strong as `drive` and a melody, one text of eight notes for each bar where `.` rests."""
        sounds = WriteSounds
        count = round(beat * 4 * len(chords) * sounds.RATE)
        left, right = np.zeros(count), np.zeros(count)
        for bar, (chord, line) in enumerate(zip(chords, melody, strict=True)):
            start = bar * 4 * beat
            for note in chord:
                tone = sounds.pad(note + 12, 4 * beat + 0.5)
                sounds.mix(left, tone, start, 0.045)
                sounds.mix(right, tone, start + 0.013, 0.045)
            for place in (0.0, 1.5, 2.0, 3.5) if drive > 0.5 else (0.0, 2.0):
                bass = sounds.ring(0.7, [(sounds.pitch(chord[0]), 1.0, 0.22), (sounds.pitch(chord[0]) * 2, 0.3, 0.10)])
                sounds.mix(left, bass, start + place * beat, 0.20)
                sounds.mix(right, bass, start + place * beat, 0.20)
            for eighth in range(8):
                note = chord[(0, 2, 1, 2, 0, 2, 1, 2)[eighth]] + 24
                broken = sounds.glass(sounds.pitch(note), 0.6, 0.14)
                sounds.mix(left if eighth % 2 else right, broken, start + eighth * beat / 2, 0.07)
                shake = sounds.shaker(40 + eighth % 3, 0.018 if eighth % 2 else 0.032)
                sounds.mix(left, shake, start + eighth * beat / 2, 0.05 * drive)
                sounds.mix(right, shake, start + eighth * beat / 2, 0.06 * drive)
            for eighth, value in enumerate(line.split()):
                if value != ".":
                    sung = sounds.glass(sounds.pitch(int(value)), 1.6, 0.42)
                    sounds.mix(left, sung, start + eighth * beat / 2, 0.17)
                    sounds.mix(right, sung, start + eighth * beat / 2 + 0.007, 0.15)
                    sounds.mix(left, sung, start + (eighth / 2 + 0.75) * beat, 0.035)
                    sounds.mix(right, sung, start + (eighth / 2 + 1.5) * beat, 0.035)
        loudest = max(np.max(np.abs(left)), np.max(np.abs(right)))
        sounds.write(name, 0.7 * left / loudest, 0.7 * right / loudest)

    @staticmethod
    def write_pieces() -> None:
        d, a, b, g, f = (38, 57, 66), (45, 52, 61), (47, 54, 62), (43, 50, 59), (42, 57, 61)
        play = [
            "78 . 81 . 86 . 81 78",
            "76 . . 73 . 76 . .",
            "74 . 78 . 83 . 81 78",
            "79 . 78 . 74 . . .",
            "78 . 81 . 86 88 90 .",
            "88 . 85 . 81 . . .",
            "83 . 81 . 79 . 78 .",
            "76 . 79 . 76 . 73 .",
            "74 . . 78 . . 81 .",
            "83 . 81 . 78 . . .",
            "79 . . 83 . . 86 .",
            "85 . 83 . 81 . . .",
            "90 . 86 . 81 . 78 .",
            "79 . 83 . 86 . 83 .",
            "81 . 79 . 78 . 76 .",
            "74 . . . . . . .",
        ]
        WriteSounds.write_music("play", 60 / 118, [d, a, b, g, d, a, g, a, b, f, g, a, d, g, a, d], play, 1.0)
        menu = [
            "78 . . . 81 . . .",
            "79 . . 78 . . 74 .",
            "76 . . . 81 . . .",
            "78 . . . . . . .",
            "78 . . . 83 . . .",
            "81 . . 79 . . 78 .",
            "76 . 79 . 78 . 73 .",
            "74 . . . . . . .",
        ]
        WriteSounds.write_music("menu", 60 / 84, [d, g, a, b, b, g, a, d], menu, 0.25)

    @staticmethod
    def main() -> None:
        WriteSounds.AUDIO.mkdir(parents=True, exist_ok=True)
        WriteSounds.write_effects()
        WriteSounds.write_rolling()
        WriteSounds.write_pieces()


if __name__ == "__main__":
    WriteSounds.main()
