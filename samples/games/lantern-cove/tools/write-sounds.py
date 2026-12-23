"""Synthesizes every sound of the game into `content/audio/`: the effects, the loops of the surf, the night, the fire and the bow wave, the jingles and the two pieces of music.

Run it from the repository with `uv run --with numpy --with soundfile samples/games/lantern-cove/tools/write-sounds.py`. The same run always writes the same files. A loop is made on a circle, where the tail of its last note rings into its first one, so it repeats without a seam.
"""

from pathlib import Path

import numpy as np
import soundfile


class GameSounds:
    """Synthesizes and writes the sounds of the game."""

    AUDIO = Path(__file__).resolve().parents[1] / "content" / "audio"
    RATE = 44100

    @staticmethod
    def time(duration: float) -> np.ndarray:
        return np.arange(round(duration * GameSounds.RATE)) / GameSounds.RATE

    @staticmethod
    def noise(duration: float, seed: int, low: float, high: float) -> np.ndarray:
        """Returns noise between two frequencies with a peak of about one. It is filtered on a circle, so its end runs into its start."""
        count = round(duration * GameSounds.RATE)
        spectrum = np.fft.rfft(np.random.default_rng(seed).standard_normal(count))
        frequencies = np.maximum(np.fft.rfftfreq(count, 1 / GameSounds.RATE), 1.0)
        gain = 1 / np.sqrt((1 + (low / frequencies) ** 4) * (1 + (frequencies / high) ** 4))
        signal = np.fft.irfft(spectrum * gain, count)
        return signal / (3 * np.std(signal))

    @staticmethod
    def ring(duration: float, partials: list) -> np.ndarray:
        """Sums damped sines, each a frequency, a loudness and a decay in seconds, the way struck wood, shell or metal rings."""
        t = GameSounds.time(duration)
        return sum(loudness * np.sin(2 * np.pi * frequency * t) * np.exp(-t / decay) for frequency, loudness, decay in partials)

    @staticmethod
    def glide(duration: float, start: float, end: float, decay: float) -> np.ndarray:
        """Returns a sine that glides from one pitch to another while it fades."""
        t = GameSounds.time(duration)
        pitch = end + (start - end) * np.exp(-t / (duration / 4))
        return np.sin(2 * np.pi * np.cumsum(pitch) / GameSounds.RATE) * np.exp(-t / decay)

    @staticmethod
    def swell(duration: float, attack: float, decay: float) -> np.ndarray:
        """Returns the envelope that rises within the attack and then fades."""
        t = GameSounds.time(duration)
        return np.minimum(t / attack, 1.0) * np.exp(-np.maximum(t - attack, 0.0) / decay)

    @staticmethod
    def finish(signal: np.ndarray, peak: float) -> np.ndarray:
        """Sets the peak of an effect and ends it in silence."""
        fade = min(len(signal) // 4, round(0.03 * GameSounds.RATE))
        result = signal.copy()
        result[-fade:] *= np.linspace(1, 0, fade)
        return result * peak / np.max(np.abs(result))

    @staticmethod
    def write(name: str, *channels: np.ndarray) -> None:
        path = GameSounds.AUDIO / f"{name}.ogg"
        path.parent.mkdir(parents=True, exist_ok=True)
        soundfile.write(path, np.stack(channels, axis=1), GameSounds.RATE, format="OGG", subtype="VORBIS")
        print(f"Wrote `{name}.ogg` with {path.stat().st_size} bytes.")

    @staticmethod
    def write_interface() -> None:
        GameSounds.write("ui/click", GameSounds.finish(GameSounds.ring(0.12, [(880, 1.0, 0.018), (1760, 0.3, 0.010)]), 0.5))
        confirm = np.zeros(round(0.42 * GameSounds.RATE))
        for index, pitch in enumerate((659.3, 987.8)):
            GameSounds.mix(confirm, GameSounds.pluck(pitch, 0.3, 0.09), 0.09 * index, 1.0)
        GameSounds.write("ui/confirm", GameSounds.finish(confirm, 0.5))
        GameSounds.write("ui/back", GameSounds.finish(GameSounds.ring(0.18, [(440, 1.0, 0.04), (880, 0.25, 0.02)]), 0.5))

    @staticmethod
    def mix(target: np.ndarray, signal: np.ndarray, start: float, loudness: float) -> None:
        """Adds a sound into a longer one, whose end wraps around to its start."""
        places = (np.arange(len(signal)) + round(start * GameSounds.RATE)) % len(target)
        np.add.at(target, places, signal * loudness)

    @staticmethod
    def pluck(pitch: float, duration: float, decay: float) -> np.ndarray:
        """Returns a note of a wooden thumb piano: a warm tone with a short bright tine at its start."""
        t = GameSounds.time(duration)
        tone = np.sin(2 * np.pi * pitch * t) * np.exp(-t / decay)
        body = 0.25 * np.sin(4 * np.pi * pitch * t) * np.exp(-t / (decay * 0.5))
        tine = 0.12 * np.sin(2 * np.pi * pitch * 5.4 * t) * np.exp(-t / 0.03)
        return (tone + body + tine) * np.minimum(t / 0.003, 1.0)

    @staticmethod
    def write_effects() -> None:
        for index, seed in enumerate((11, 12, 13), 1):
            grass = GameSounds.noise(0.16, seed, 500, 3200 + 300 * index) * GameSounds.swell(0.16, 0.012, 0.035)
            GameSounds.write(f"effects/step-{index}", GameSounds.finish(grass + 0.5 * GameSounds.glide(0.16, 150, 70, 0.03), 0.45))
            plank = GameSounds.ring(0.18, [(170 + 14 * index, 1.0, 0.035), (412 + 20 * index, 0.4, 0.02)])
            GameSounds.write(f"effects/plank-{index}", GameSounds.finish(plank + 0.2 * GameSounds.noise(0.18, seed + 9, 400, 2500) * GameSounds.swell(0.18, 0.002, 0.015), 0.5))
        for index, seed in enumerate((21, 22), 1):
            GameSounds.write(f"effects/swing-{index}", GameSounds.finish(GameSounds.whoosh(seed, 900 + 250 * index), 0.45))
            shell = GameSounds.ring(0.25, [(620 + 90 * index, 1.0, 0.03), (1480 + 130 * index, 0.5, 0.018), (240, 0.7, 0.05)])
            GameSounds.write(f"effects/hit-{index}", GameSounds.finish(shell + 0.4 * GameSounds.noise(0.25, seed + 5, 800, 6000) * GameSounds.swell(0.25, 0.001, 0.02), 0.7))
        splash = GameSounds.noise(0.9, 31, 350, 5200) * GameSounds.swell(0.9, 0.02, 0.18) + 0.7 * GameSounds.glide(0.9, 260, 60, 0.10)
        for drop in range(9):
            GameSounds.mix(splash, GameSounds.glide(0.09, 700 + 130 * (drop % 4), 1500 + 90 * drop, 0.025), 0.16 + 0.055 * drop, 0.16)
        GameSounds.write("effects/splash", GameSounds.finish(splash, 0.7))
        thud = GameSounds.ring(0.4, [(96, 1.0, 0.09), (188, 0.6, 0.05), (330, 0.3, 0.03)]) + 0.2 * GameSounds.noise(0.4, 41, 200, 2000) * GameSounds.swell(0.4, 0.002, 0.03)
        GameSounds.write("effects/thud", GameSounds.finish(thud, 0.7))
        lift = GameSounds.ring(0.3, [(262, 1.0, 0.05), (524, 0.4, 0.03)])
        GameSounds.mix(lift, GameSounds.ring(0.2, [(392, 1.0, 0.05), (784, 0.3, 0.03)]), 0.07, 0.9)
        GameSounds.write("effects/lift", GameSounds.finish(lift, 0.55))
        GameSounds.write("effects/hurt", GameSounds.finish(GameSounds.glide(0.35, 520, 190, 0.11) + 0.4 * GameSounds.glide(0.35, 1040, 380, 0.07), 0.6))
        beaten = GameSounds.glide(0.5, 900, 180, 0.16) + 0.3 * GameSounds.noise(0.5, 51, 1500, 7000) * GameSounds.swell(0.5, 0.002, 0.05)
        GameSounds.write("effects/beaten", GameSounds.finish(beaten, 0.55))
        claws = np.zeros(round(0.3 * GameSounds.RATE))
        for start in (0.0, 0.11):
            GameSounds.mix(claws, GameSounds.ring(0.08, [(2100, 1.0, 0.008), (3300, 0.6, 0.006), (900, 0.5, 0.012)]), start, 1.0)
        GameSounds.write("effects/claws", GameSounds.finish(claws, 0.5))
        ignite = GameSounds.noise(1.6, 61, 90, 1800) * GameSounds.swell(1.6, 0.14, 0.42) + 0.6 * GameSounds.glide(1.6, 55, 110, 0.4)
        GameSounds.write("effects/ignite", GameSounds.finish(ignite, 0.85))

    @staticmethod
    def whoosh(seed: int, center: float) -> np.ndarray:
        """Returns air that moves past: noise whose loudness rises and falls."""
        t = GameSounds.time(0.26)
        return GameSounds.noise(0.26, seed, center * 0.6, center * 2.2) * np.sin(np.pi * t / 0.26) ** 2.5

    @staticmethod
    def write_loops() -> None:
        t = GameSounds.time(12.0)
        waves = 0.32 + 0.68 * (0.5 - 0.5 * np.cos(2 * np.pi * t / 6.0)) ** 2.2
        drift = 0.32 + 0.68 * (0.5 - 0.5 * np.cos(2 * np.pi * (t / 6.0 - 0.12))) ** 2.2
        deep = 0.8 * GameSounds.noise(12.0, 73, 60, 420)
        GameSounds.write("loops/surf", 0.42 * (GameSounds.noise(12.0, 71, 250, 3600) * waves + deep * waves), 0.42 * (GameSounds.noise(12.0, 72, 250, 3600) * drift + deep * drift))
        left, right = np.zeros(len(t)), np.zeros(len(t))
        for chirp in range(16):
            pitch = 4100 + 260 * (chirp % 3)
            song = np.sin(2 * np.pi * pitch * GameSounds.time(0.42)) * np.maximum(np.sin(2 * np.pi * 26 * GameSounds.time(0.42)), 0.0) ** 2 * GameSounds.swell(0.42, 0.08, 0.16)
            near = left if chirp % 2 else right
            far = right if chirp % 2 else left
            GameSounds.mix(near, song, chirp * 0.75 + 0.09 * (chirp % 3), 0.10)
            GameSounds.mix(far, song, chirp * 0.75 + 0.09 * (chirp % 3) + 0.012, 0.04)
        wind = GameSounds.noise(12.0, 75, 80, 500) * (0.6 + 0.4 * np.sin(2 * np.pi * t / 12.0))
        GameSounds.write("loops/night", left + 0.22 * wind, right + 0.22 * wind)
        fire = 0.5 * GameSounds.noise(6.0, 81, 70, 650) * (0.8 + 0.2 * np.sin(2 * np.pi * GameSounds.time(6.0) / 1.5))
        randomness = np.random.default_rng(82)
        for _ in range(46):
            crack = GameSounds.noise(0.03, int(randomness.integers(1000, 9999)), 900, 8000) * GameSounds.swell(0.03, 0.001, 0.005)
            GameSounds.mix(fire, crack, float(randomness.uniform(0, 6)), float(randomness.uniform(0.15, 0.7)))
        GameSounds.write("loops/fire", 0.75 * fire / np.max(np.abs(fire)))
        lap = GameSounds.time(4.0)
        GameSounds.write("loops/wake", 0.5 * GameSounds.noise(4.0, 91, 300, 2600) * (0.55 + 0.45 * np.sin(2 * np.pi * lap / 1.0) ** 2))

    @staticmethod
    def pitch(note: int) -> float:
        """Returns the frequency of a note of MIDI."""
        return 440.0 * 2 ** ((note - 69) / 12)

    @staticmethod
    def write_jingles() -> None:
        for name, notes, step in (("dawn", (60, 64, 67, 72, 76), 0.13), ("dusk", (69, 65, 62, 57), 0.22), ("beacon", (67, 72, 76, 79, 84), 0.10), ("ending", (60, 67, 72, 76, 74, 79, 84), 0.18)):
            piece = np.zeros(round((step * len(notes) + 1.6) * GameSounds.RATE))
            for index, note in enumerate(notes):
                GameSounds.mix(piece, GameSounds.pluck(GameSounds.pitch(note), 1.5, 0.45), step * index, 1.0)
                GameSounds.mix(piece, GameSounds.pluck(GameSounds.pitch(note - 12), 1.5, 0.5), step * index, 0.4)
            GameSounds.write(f"jingles/{name}", GameSounds.finish(piece, 0.6))

    @staticmethod
    def pad(note: int, duration: float) -> np.ndarray:
        """Returns a soft held tone of three voices that drift apart."""
        t = GameSounds.time(duration)
        envelope = np.minimum(t / 0.6, 1.0) * np.minimum((duration - t) / 0.6, 1.0)
        pitch = GameSounds.pitch(note)
        return sum(np.sin(2 * np.pi * pitch * detune * t) + 0.2 * np.sin(4 * np.pi * pitch * detune * t) for detune in (0.997, 1.0, 1.003)) * envelope / 3

    @staticmethod
    def write_music(name: str, beat: float, chords: list, melody: list, soft: float) -> None:
        """Writes a piece that repeats: a pad and a bass for the chord of each bar, a broken chord in eighths and a melody, one text of eight notes for each bar where `.` rests."""
        length = beat * 4 * len(chords)
        left, right = np.zeros(round(length * GameSounds.RATE)), np.zeros(round(length * GameSounds.RATE))
        for bar, (chord, line) in enumerate(zip(chords, melody, strict=True)):
            start = bar * 4 * beat
            for note in chord:
                tone = GameSounds.pad(note, 4 * beat + 0.6)
                GameSounds.mix(left, tone, start, 0.055)
                GameSounds.mix(right, tone, start + 0.011, 0.055)
            for half in range(2):
                bass = GameSounds.pluck(GameSounds.pitch(chord[0] - 12), 2.0, 0.55)
                GameSounds.mix(left, bass, start + half * 2 * beat, 0.20 * soft)
                GameSounds.mix(right, bass, start + half * 2 * beat, 0.20 * soft)
            for eighth in range(8):
                note = chord[(0, 1, 2, 1, 2, 1, 0, 1)[eighth]] + 12
                broken = GameSounds.pluck(GameSounds.pitch(note), 1.0, 0.22)
                GameSounds.mix(left if eighth % 2 else right, broken, start + eighth * beat / 2, 0.085 * soft)
            for eighth, value in enumerate(line.split()):
                if value != ".":
                    sung = GameSounds.pluck(GameSounds.pitch(int(value)), 2.0, 0.50)
                    GameSounds.mix(left, sung, start + eighth * beat / 2, 0.19)
                    GameSounds.mix(right, sung, start + eighth * beat / 2 + 0.006, 0.17)
                    GameSounds.mix(right, sung, start + (eighth / 2 + 1.5) * beat, 0.045)
        loudest = max(np.max(np.abs(left)), np.max(np.abs(right)))
        GameSounds.write(f"music/{name}", 0.7 * left / loudest, 0.7 * right / loudest)

    @staticmethod
    def write_pieces() -> None:
        c, g, a, f, d, e = (48, 55, 64), (43, 50, 59), (45, 52, 60), (41, 48, 57), (38, 45, 53), (40, 47, 56)
        day = [
            "76 . 79 . 76 74 72 .",
            "74 . 71 . 67 . . .",
            "72 . 76 . 72 71 69 .",
            "69 . 72 . 77 . 76 .",
            "76 . 79 . 84 83 79 .",
            "74 . 79 . 74 . . .",
            "77 76 74 . 72 . 69 .",
            "71 . 74 . 71 . . .",
            "69 . 72 76 . 72 . .",
            "77 . 76 . 72 . . .",
            "79 . 76 72 . 67 . .",
            "74 . 76 74 71 . 67 .",
            "69 . 72 76 . 81 . .",
            "77 . 76 74 72 . . .",
            "74 . 77 . 76 . 74 .",
            "71 . 74 . 79 . . .",
        ]
        GameSounds.write_music("day", 60 / 104, [c, g, a, f, c, g, f, g, a, f, c, g, a, f, d, g], day, 1.0)
        night = [
            "69 . . . 72 . 71 .",
            "69 . . . . . 64 .",
            "65 . . . 69 . 67 .",
            "64 . . . . . . .",
            "69 . . . 76 . 74 .",
            "72 . . . 69 . . .",
            "65 . 69 . 72 . 71 .",
            "68 . . . 71 . . .",
        ]
        GameSounds.write_music("night", 60 / 76, [a, a, f, e, a, f, d, e], night, 0.7)

    @staticmethod
    def main() -> None:
        GameSounds.write_interface()
        GameSounds.write_effects()
        GameSounds.write_loops()
        GameSounds.write_jingles()
        GameSounds.write_pieces()


if __name__ == "__main__":
    GameSounds.main()
