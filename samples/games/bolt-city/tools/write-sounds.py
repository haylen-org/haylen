"""Synthesizes every sound of the game into `content/audio/`: the interface, the effects, the loops of the districts, the weather and the cars, the jingles and the two layers of the music, which have one length and one beat.

Run it from the repository with `uv run --with numpy --with soundfile samples/games/bolt-city/tools/write-sounds.py`. The same run always writes the same files. A loop is made on a circle, where the tail of its last note rings into its first one, so it repeats without a seam.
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
        """Sums damped sines, each a frequency, a loudness and a decay in seconds, the way struck metal, glass or wood rings."""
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
    def mix(target: np.ndarray, signal: np.ndarray, start: float, loudness: float) -> None:
        """Adds a sound into a longer one, whose end wraps around to its start."""
        places = (np.arange(len(signal)) + round(start * GameSounds.RATE)) % len(target)
        np.add.at(target, places, signal * loudness)

    @staticmethod
    def pluck(pitch: float, duration: float, decay: float) -> np.ndarray:
        """Returns a note of an electric piano: a warm tone with a short bright tine at its start."""
        t = GameSounds.time(duration)
        tone = np.sin(2 * np.pi * pitch * t) * np.exp(-t / decay)
        body = 0.25 * np.sin(4 * np.pi * pitch * t) * np.exp(-t / (decay * 0.5))
        tine = 0.12 * np.sin(2 * np.pi * pitch * 5.4 * t) * np.exp(-t / 0.03)
        return (tone + body + tine) * np.minimum(t / 0.003, 1.0)

    @staticmethod
    def pitch(note: int) -> float:
        """Returns the frequency of a note of MIDI."""
        return 440.0 * 2 ** ((note - 69) / 12)

    @staticmethod
    def pad(note: int, duration: float) -> np.ndarray:
        """Returns a soft held tone of three voices that drift apart."""
        t = GameSounds.time(duration)
        envelope = np.minimum(t / 0.6, 1.0) * np.minimum((duration - t) / 0.6, 1.0)
        pitch = GameSounds.pitch(note)
        return sum(np.sin(2 * np.pi * pitch * detune * t) + 0.2 * np.sin(4 * np.pi * pitch * detune * t) for detune in (0.997, 1.0, 1.003)) * envelope / 3

    @staticmethod
    def hiss(duration: float, seed: int, low: float, high: float, attack: float, decay: float) -> np.ndarray:
        """Returns a burst of noise that rises within the attack and then fades."""
        return GameSounds.noise(duration, seed, low, high) * GameSounds.swell(duration, attack, decay)

    @staticmethod
    def buzz(duration: float, pitch: float, voices: int) -> np.ndarray:
        """Returns a tone with softer and softer overtones, the way an engine, a horn or a motor hums."""
        t = GameSounds.time(duration)
        return sum(np.sin(2 * np.pi * pitch * voice * t + voice) / voice for voice in range(1, voices + 1))

    @staticmethod
    def write_interface() -> None:
        GameSounds.write("ui/click", GameSounds.finish(GameSounds.ring(0.12, [(1040, 1.0, 0.016), (2090, 0.35, 0.009)]), 0.5))
        confirm = np.zeros(round(0.42 * GameSounds.RATE))
        for index, note in enumerate((74, 81)):
            GameSounds.mix(confirm, GameSounds.pluck(GameSounds.pitch(note), 0.3, 0.09), 0.08 * index, 1.0)
        GameSounds.write("ui/confirm", GameSounds.finish(confirm, 0.5))
        GameSounds.write("ui/back", GameSounds.finish(GameSounds.ring(0.18, [(494, 1.0, 0.04), (988, 0.25, 0.02)]), 0.5))

    @staticmethod
    def write_steps() -> None:
        for index, seed in enumerate((11, 12, 13), 1):
            sole = GameSounds.hiss(0.15, seed, 700, 3600 + 300 * index, 0.004, 0.022) + 0.7 * GameSounds.glide(0.15, 170 + 12 * index, 80, 0.028)
            GameSounds.write(f"effects/step-{index}", GameSounds.finish(sole, 0.45))
        GameSounds.write("effects/jump", GameSounds.finish(GameSounds.glide(0.24, 240, 560, 0.08) + 0.4 * GameSounds.hiss(0.24, 15, 600, 3000, 0.02, 0.04), 0.5))
        splash = GameSounds.hiss(0.9, 31, 350, 5200, 0.02, 0.18) + 0.7 * GameSounds.glide(0.9, 260, 60, 0.10)
        for drop in range(9):
            GameSounds.mix(splash, GameSounds.glide(0.09, 700 + 130 * (drop % 4), 1500 + 90 * drop, 0.025), 0.16 + 0.055 * drop, 0.16)
        GameSounds.write("effects/splash", GameSounds.finish(splash, 0.7))
        GameSounds.write("effects/hurt", GameSounds.finish(GameSounds.glide(0.35, 480, 170, 0.11) + 0.4 * GameSounds.glide(0.35, 960, 340, 0.07), 0.6))
        for index, start in enumerate((520, 620), 1):
            GameSounds.write(f"effects/gasp-{index}", GameSounds.finish(GameSounds.glide(0.3, start, start * 1.7, 0.10) + 0.3 * GameSounds.hiss(0.3, 17 + index, 1200, 5000, 0.03, 0.06), 0.5))

    @staticmethod
    def write_launcher() -> None:
        for index, seed in enumerate((21, 22), 1):
            shot = GameSounds.glide(0.22, 1900 + 180 * index, 280, 0.05) + 0.5 * GameSounds.ring(0.22, [(310 + 20 * index, 1.0, 0.04)]) + 0.5 * GameSounds.hiss(0.22, seed, 1500, 8000, 0.001, 0.018)
            GameSounds.write(f"effects/shot-{index}", GameSounds.finish(shot, 0.6))
            spark = GameSounds.ring(0.3, [(2700 + 420 * index, 1.0, 0.05), (4100 + 300 * index, 0.5, 0.03)]) + 0.5 * GameSounds.hiss(0.3, seed + 4, 2000, 9000, 0.001, 0.02)
            GameSounds.write(f"effects/ricochet-{index}", GameSounds.finish(spark, 0.45))
        launch = GameSounds.glide(0.6, 220, 1100, 0.18) + 0.6 * GameSounds.hiss(0.6, 25, 400, 4000, 0.02, 0.14) + 0.7 * GameSounds.glide(0.6, 130, 50, 0.10)
        GameSounds.write("effects/launch", GameSounds.finish(launch, 0.7))
        burst = GameSounds.hiss(1.4, 27, 50, 1700, 0.003, 0.26) + 0.9 * GameSounds.glide(1.4, 150, 34, 0.30) + 0.25 * GameSounds.hiss(1.4, 28, 2000, 9000, 0.002, 0.09)
        GameSounds.write("effects/burst", GameSounds.finish(burst, 0.9))

    @staticmethod
    def write_weapons() -> None:
        """Writes the bubble horn, the frost blower and the firework tube."""
        GameSounds.write("effects/swap", GameSounds.finish(GameSounds.ring(0.22, [(620, 1.0, 0.03), (1240, 0.5, 0.02)]) + 0.5 * GameSounds.hiss(0.22, 201, 1200, 5000, 0.004, 0.02), 0.45))
        for index, pitch in enumerate((300, 350), 1):
            blow = GameSounds.glide(0.4, pitch, pitch * 2.3, 0.14) + 0.35 * GameSounds.glide(0.4, pitch * 2, pitch * 3.8, 0.09) + 0.25 * GameSounds.hiss(0.4, 203 + index, 500, 2600, 0.03, 0.07)
            GameSounds.write(f"effects/bubble-{index}", GameSounds.finish(blow, 0.55))
        caught = np.zeros(round(0.9 * GameSounds.RATE))
        for index, note in enumerate((67, 71, 74, 79)):
            GameSounds.mix(caught, GameSounds.glide(0.4, GameSounds.pitch(note), GameSounds.pitch(note + 1), 0.13), 0.09 * index, 0.8)
        GameSounds.write("effects/caught", GameSounds.finish(caught, 0.55))
        pop = GameSounds.glide(0.16, 420, 1500, 0.025) + 0.6 * GameSounds.hiss(0.16, 207, 1500, 9000, 0.001, 0.012)
        GameSounds.write("effects/pop", GameSounds.finish(pop, 0.6))
        t = GameSounds.time(2.0)
        breath = GameSounds.noise(2.0, 209, 1400, 7500) * (0.85 + 0.15 * np.sin(2 * np.pi * 7 * t)) + 0.3 * GameSounds.noise(2.0, 210, 250, 900)
        GameSounds.write("loops/frost", GameSounds.level(breath, 0.5))
        freeze = GameSounds.ring(1.1, [(1760, 0.8, 0.2), (2637, 0.8, 0.25), (3520, 0.6, 0.18), (4699, 0.4, 0.14)]) * np.minimum(GameSounds.time(1.1) / 0.05, 1.0)
        for crack in range(6):
            GameSounds.mix(freeze, GameSounds.hiss(0.05, 211 + crack, 2500, 9000, 0.001, 0.008), 0.04 + 0.055 * crack, 0.7)
        GameSounds.write("effects/freeze", GameSounds.finish(freeze, 0.55))
        shatter = 0.8 * GameSounds.hiss(1.0, 221, 1500, 9000, 0.001, 0.05)
        for shard in range(12):
            GameSounds.mix(shatter, GameSounds.ring(0.3, [(2300 + 330 * (shard * 5 % 9), 1.0, 0.05), (4700 + 210 * shard, 0.4, 0.03)]), 0.02 + 0.045 * shard, 0.5 - 0.03 * shard)
        GameSounds.write("effects/shatter", GameSounds.finish(shatter, 0.65))
        flight = GameSounds.hiss(1.0, 231, 600, 6000, 0.04, 0.3) + 0.8 * GameSounds.glide(1.0, 520, 1700, 0.45) * np.minimum(GameSounds.time(1.0) / 0.03, 1.0)
        GameSounds.write("effects/rocket", GameSounds.finish(flight, 0.6))
        stars = 0.6 * GameSounds.glide(1.6, 120, 40, 0.2)
        for spark in range(22):
            GameSounds.mix(
                stars,
                GameSounds.hiss(0.05, 241 + spark, 2500, 10000, 0.001, 0.007) + 0.4 * GameSounds.ring(0.05, [(2600 + 190 * (spark * 7 % 11), 1.0, 0.012)]),
                0.12 + 0.05 * spark,
                0.9 - 0.03 * spark,
            )
        GameSounds.write("effects/stars", GameSounds.finish(stars, 0.7))

    @staticmethod
    def write_machines() -> None:
        for index in (1, 2):
            clang = GameSounds.ring(0.5, [(410 + 60 * index, 1.0, 0.09), (1130 + 90 * index, 0.7, 0.07), (1870 + 70 * index, 0.4, 0.05), (2950, 0.2, 0.03)]) + 0.3 * GameSounds.hiss(
                0.5, 40 + index, 900, 6000, 0.001, 0.02
            )
            GameSounds.write(f"effects/clang-{index}", GameSounds.finish(clang, 0.65))
        breakdown = GameSounds.glide(1.1, 820, 90, 0.35) * (0.7 + 0.3 * np.sign(np.sin(2 * np.pi * 23 * GameSounds.time(1.1))))
        for part in range(8):
            GameSounds.mix(breakdown, GameSounds.ring(0.2, [(700 + 370 * (part * 3 % 5), 1.0, 0.03), (2300 + 140 * part, 0.4, 0.02)]), 0.12 + 0.09 * part, 0.45)
        GameSounds.write("effects/breakdown", GameSounds.finish(breakdown, 0.75))
        alert = np.zeros(round(0.5 * GameSounds.RATE))
        for index, tone in enumerate((740, 1110)):
            GameSounds.mix(alert, GameSounds.buzz(0.16, tone, 3) * GameSounds.swell(0.16, 0.008, 0.06), 0.15 * index, 1.0)
        GameSounds.write("effects/alert", GameSounds.finish(alert, 0.55))
        crunch = np.zeros(round(0.6 * GameSounds.RATE))
        for crack in range(7):
            GameSounds.mix(crunch, GameSounds.hiss(0.09, 50 + crack, 500, 4200, 0.001, 0.014) + 0.6 * GameSounds.ring(0.09, [(230 + 60 * (crack % 3), 1.0, 0.02)]), 0.045 * crack, 1.0 - 0.1 * crack)
        GameSounds.write("effects/crunch", GameSounds.finish(crunch, 0.7))
        bump = GameSounds.ring(0.5, [(74, 1.0, 0.11), (148, 0.6, 0.06), (390, 0.35, 0.04), (930, 0.15, 0.03)]) + 0.35 * GameSounds.hiss(0.5, 61, 200, 2600, 0.001, 0.04)
        GameSounds.write("effects/bump", GameSounds.finish(bump, 0.8))
        door = GameSounds.ring(0.35, [(110, 1.0, 0.06), (240, 0.5, 0.03)]) + 0.4 * GameSounds.hiss(0.35, 63, 400, 3000, 0.002, 0.02)
        GameSounds.write("effects/door", GameSounds.finish(door, 0.6))
        honk = (GameSounds.buzz(0.55, 392, 5) + 0.8 * GameSounds.buzz(0.55, 494, 5)) * np.minimum(GameSounds.time(0.55) / 0.02, 1.0)
        GameSounds.write("effects/horn", GameSounds.finish(honk, 0.55))

    @staticmethod
    def write_thunder() -> None:
        for index, seed in enumerate((71, 75), 1):
            thunder = GameSounds.hiss(4.0, seed, 30, 420, 0.05, 1.1) + 0.5 * GameSounds.hiss(4.0, seed + 1, 400, 3500, 0.01, 0.16)
            GameSounds.mix(thunder, GameSounds.hiss(2.4, seed + 2, 28, 260, 0.25, 0.7), 0.7 + 0.3 * index, 0.8)
            GameSounds.write(f"effects/thunder-{index}", GameSounds.finish(thunder, 0.85))

    @staticmethod
    def level(signal: np.ndarray, peak: float) -> np.ndarray:
        return signal * peak / np.max(np.abs(signal))

    @staticmethod
    def write_motors() -> None:
        t = GameSounds.time(2.0)
        engine = GameSounds.buzz(2.0, 55, 9) * (0.8 + 0.2 * np.sin(2 * np.pi * 27.5 * t)) + 0.5 * GameSounds.noise(2.0, 81, 80, 900)
        GameSounds.write("loops/engine", GameSounds.level(engine, 0.6))
        skid = GameSounds.noise(2.0, 83, 900, 3400) * (0.8 + 0.2 * np.sin(2 * np.pi * 11 * t)) + 0.35 * np.sin(2 * np.pi * 1150 * t + 3 * np.sin(2 * np.pi * 6 * t))
        GameSounds.write("loops/skid", GameSounds.level(skid, 0.55))
        sweep = 760 + 190 * np.sin(2 * np.pi * t)
        phase = 2 * np.pi * np.cumsum(sweep) / GameSounds.RATE
        phase *= round(phase[-1] / (2 * np.pi)) * 2 * np.pi / phase[-1]
        GameSounds.write("loops/siren", GameSounds.level(np.sin(phase) + 0.3 * np.sin(2 * phase), 0.5))
        drill = GameSounds.buzz(2.0, 118, 6) * (0.65 + 0.35 * np.sin(2 * np.pi * 9 * t)) + 0.4 * GameSounds.noise(2.0, 85, 1200, 6000)
        for turn in range(8):
            GameSounds.mix(drill, GameSounds.ring(0.12, [(1900, 1.0, 0.02), (2900, 0.5, 0.012)]), 0.25 * turn, 1.4)
        GameSounds.write("loops/repair", GameSounds.level(drill, 0.55))

    @staticmethod
    def birds(target: np.ndarray, other: np.ndarray, seed: int, count: int) -> None:
        """Adds the short songs of birds at random moments between two channels."""
        randomness = np.random.default_rng(seed)
        length = len(target) / GameSounds.RATE
        for _ in range(count):
            start, side = float(randomness.uniform(0, length)), float(randomness.uniform(0.2, 0.8))
            pitch = float(randomness.uniform(2300, 3900))
            for note in range(int(randomness.integers(2, 5))):
                song = GameSounds.glide(0.14, pitch * (1 + 0.12 * (note % 2)), pitch * 0.86, 0.045) * np.minimum(GameSounds.time(0.14) / 0.01, 1.0)
                GameSounds.mix(target, song, start + 0.15 * note, 0.13 * side)
                GameSounds.mix(other, song, start + 0.15 * note + 0.008, 0.13 * (1 - side))

    @staticmethod
    def write_places() -> None:
        length = 12.0
        t = GameSounds.time(length)
        breath = 0.7 + 0.3 * np.sin(2 * np.pi * t / length)
        air = [GameSounds.noise(length, seed, 80, 520) * breath for seed in (91, 92)]
        left, right = 0.35 * air[0], 0.35 * air[1]
        GameSounds.birds(left, right, 101, 9)
        for bell in range(3):
            GameSounds.mix(left, GameSounds.ring(1.6, [(1318, 1.0, 0.35), (2637, 0.4, 0.2)]), 2.5 + 3.7 * bell, 0.035)
        GameSounds.write("loops/old-town", left, right)
        left, right = 0.45 * air[0] + 0.05 * GameSounds.buzz(length, 50, 3), 0.45 * air[1] + 0.05 * GameSounds.buzz(length, 50, 3)
        for call in range(5):
            gull = GameSounds.glide(0.5, 1500, 900, 0.16) * np.minimum(GameSounds.time(0.5) / 0.05, 1.0)
            GameSounds.mix(left if call % 2 else right, gull, 1.1 + 2.3 * call, 0.09)
            GameSounds.mix(left if call % 2 else right, gull, 1.55 + 2.3 * call, 0.07)
        for knock in range(4):
            GameSounds.mix(right, GameSounds.ring(1.2, [(190, 1.0, 0.25), (517, 0.5, 0.18), (1030, 0.2, 0.1)]), 0.6 + 3 * knock, 0.06)
        GameSounds.write("loops/harbor", left, right)
        traffic = [GameSounds.noise(length, seed, 60, 700) * (0.6 + 0.4 * np.sin(2 * np.pi * (2 * t / length + shift)) ** 2) for seed, shift in ((95, 0.0), (96, 0.3))]
        GameSounds.write("loops/downtown", 0.7 * traffic[0], 0.7 * traffic[1])
        left, right = 0.3 * GameSounds.noise(length, 97, 300, 2600) * breath, 0.3 * GameSounds.noise(length, 98, 300, 2600) * breath
        GameSounds.birds(left, right, 103, 20)
        GameSounds.write("loops/park", left, right)

    @staticmethod
    def write_weather() -> None:
        length = 12.0
        t = GameSounds.time(length)
        surf = []
        for seed, shift in ((71, 0.0), (72, 0.12)):
            waves = 0.32 + 0.68 * (0.5 - 0.5 * np.cos(2 * np.pi * (t / 6.0 - shift))) ** 2.2
            surf.append(0.42 * (GameSounds.noise(length, seed, 250, 3600) + 0.8 * GameSounds.noise(length, 73, 60, 420)) * waves)
        GameSounds.write("loops/surf", *surf)
        left, right = 0.2 * GameSounds.noise(length, 75, 80, 500), 0.2 * GameSounds.noise(length, 76, 80, 500)
        for chirp in range(16):
            tone = GameSounds.time(0.42)
            song = np.sin(2 * np.pi * (4100 + 260 * (chirp % 3)) * tone) * np.maximum(np.sin(2 * np.pi * 26 * tone), 0.0) ** 2 * GameSounds.swell(0.42, 0.08, 0.16)
            GameSounds.mix(left if chirp % 2 else right, song, chirp * 0.75 + 0.09 * (chirp % 3), 0.10)
        GameSounds.write("loops/night", left, right)
        rain = []
        for seed in (77, 78):
            channel = 0.6 * GameSounds.noise(length, seed, 900, 7500) + 0.35 * GameSounds.noise(length, seed + 2, 90, 600)
            randomness = np.random.default_rng(seed)
            for _ in range(260):
                drop = GameSounds.ring(0.03, [(float(randomness.uniform(1400, 5200)), 1.0, 0.005)])
                GameSounds.mix(channel, drop, float(randomness.uniform(0, length)), float(randomness.uniform(0.05, 0.3)))
            rain.append(GameSounds.level(channel, 0.6))
        GameSounds.write("loops/rain", *rain)

    @staticmethod
    def write_jingles() -> None:
        jingles = {
            "task": ((62, 69, 74), 0.11),
            "stop": ((74, 78, 81), 0.08),
            "failed": ((66, 62, 57), 0.19),
            "relay": ((62, 66, 69, 74, 78, 81), 0.10),
            "ending": ((62, 69, 74, 78, 76, 81, 86), 0.18),
        }
        for name, (notes, step) in jingles.items():
            piece = np.zeros(round((step * len(notes) + 1.6) * GameSounds.RATE))
            for index, note in enumerate(notes):
                GameSounds.mix(piece, GameSounds.pluck(GameSounds.pitch(note), 1.5, 0.45), step * index, 1.0)
                GameSounds.mix(piece, GameSounds.pluck(GameSounds.pitch(note - 12), 1.5, 0.5), step * index, 0.4)
            GameSounds.write(f"jingles/{name}", GameSounds.finish(piece, 0.6))

    @staticmethod
    def stage(length: float) -> tuple[np.ndarray, np.ndarray]:
        """Returns the two silent channels of a piece that repeats."""
        count = round(length * GameSounds.RATE)
        return np.zeros(count), np.zeros(count)

    @staticmethod
    def write_calm(beat: float, chords: list, melody: list) -> None:
        """Writes the layer of the quiet streets: a pad, a walking bass, chords on the off beats, soft brushes and a melody, one text of eight notes for each bar where `.` rests."""
        left, right = GameSounds.stage(beat * 4 * len(chords))
        for bar, (chord, line) in enumerate(zip(chords, melody, strict=True)):
            start = bar * 4 * beat
            for note in chord:
                GameSounds.mix(left, GameSounds.pad(note, 4 * beat + 0.6), start, 0.05)
                GameSounds.mix(right, GameSounds.pad(note, 4 * beat + 0.6), start + 0.011, 0.05)
            for quarter, note in enumerate((chord[0], chord[1], chord[2], chord[1])):
                bass = GameSounds.pluck(GameSounds.pitch(note - 12), 1.0, 0.30)
                GameSounds.mix(left, bass, start + quarter * beat, 0.19)
                GameSounds.mix(right, bass, start + quarter * beat, 0.19)
                for note_of_chord in chord:
                    stab = GameSounds.pluck(GameSounds.pitch(note_of_chord + 12), 0.4, 0.10)
                    GameSounds.mix(left if quarter % 2 else right, stab, start + (quarter + 0.5) * beat, 0.05)
                brush = GameSounds.hiss(0.12, 200 + quarter, 3000, 9000, 0.006, 0.03)
                GameSounds.mix(left, brush, start + quarter * beat, 0.05)
                GameSounds.mix(right, brush, start + (quarter + 0.5) * beat, 0.035)
            for eighth, value in enumerate(line.split()):
                if value != ".":
                    sung = GameSounds.pluck(GameSounds.pitch(int(value)), 1.6, 0.42)
                    place = start + (eighth // 2 + (0.5 if eighth % 2 else 0.0)) * beat
                    GameSounds.mix(left, sung, place, 0.17)
                    GameSounds.mix(right, sung, place + 0.006, 0.16)
        GameSounds.write("music/calm", *GameSounds.together(left, right, 0.62))

    @staticmethod
    def write_chase(beat: float, chords: list) -> None:
        """Writes the layer of the chases over the same chords: drums, a driving bass in eighths and a restless figure."""
        left, right = GameSounds.stage(beat * 4 * len(chords))
        kick = GameSounds.glide(0.3, 150, 44, 0.09)
        snare = GameSounds.hiss(0.22, 301, 900, 6500, 0.001, 0.05) + 0.5 * GameSounds.ring(0.22, [(196, 1.0, 0.05)])
        hat = GameSounds.hiss(0.06, 303, 5000, 12000, 0.001, 0.014)
        for bar, chord in enumerate(chords):
            start = bar * 4 * beat
            for channel in (left, right):
                for place in (0.0, 1.5, 2.0):
                    GameSounds.mix(channel, kick, start + place * beat, 0.42)
                for place in (1.0, 3.0):
                    GameSounds.mix(channel, snare, start + place * beat, 0.24)
            for eighth in range(8):
                GameSounds.mix(right if eighth % 2 else left, hat, start + eighth * beat / 2, 0.10)
                bass = GameSounds.buzz(0.24, GameSounds.pitch(chord[0] - 12 + (12 if eighth in (3, 6) else 0)), 5) * GameSounds.swell(0.24, 0.004, 0.09)
                GameSounds.mix(left, bass, start + eighth * beat / 2, 0.15)
                GameSounds.mix(right, bass, start + eighth * beat / 2, 0.15)
                figure = GameSounds.pluck(GameSounds.pitch(chord[(0, 2, 1, 2, 0, 2, 1, 2)[eighth]] + 24), 0.4, 0.09)
                GameSounds.mix(left if eighth % 2 else right, figure, start + eighth * beat / 2, 0.08)
        GameSounds.write("music/chase", *GameSounds.together(left, right, 0.7))

    @staticmethod
    def together(left: np.ndarray, right: np.ndarray, peak: float) -> tuple[np.ndarray, np.ndarray]:
        """Sets the peak of both channels by the louder one."""
        loudest = max(np.max(np.abs(left)), np.max(np.abs(right)))
        return peak * left / loudest, peak * right / loudest

    @staticmethod
    def write_music() -> None:
        d, b, g, a, e, f = (50, 57, 66), (47, 54, 62), (43, 50, 59), (45, 52, 61), (40, 47, 55), (42, 49, 57)
        chords = [d, b, g, a, d, f, g, a, b, f, g, d, e, g, d, a]
        melody = [
            "78 . 81 . 78 76 74 .",
            "74 . 78 . 73 . . .",
            "71 . 74 . 79 78 76 .",
            "76 . 73 . 69 . . .",
            "78 . 81 . 86 85 81 .",
            "81 . 78 . 73 . . .",
            "79 78 76 . 74 . 71 .",
            "73 . 76 . 81 . . .",
            "74 . 78 81 . 78 . .",
            "73 . 76 . 78 . . .",
            "79 . 78 74 . 71 . .",
            "78 . 76 74 69 . . .",
            "71 . 76 79 . 83 . .",
            "81 . 79 78 74 . . .",
            "78 . 81 . 78 . 74 .",
            "76 . 73 . 69 . . .",
        ]
        beat = 60 / 112
        GameSounds.write_calm(beat, chords, melody)
        GameSounds.write_chase(beat, chords)

    @staticmethod
    def main() -> None:
        GameSounds.write_interface()
        GameSounds.write_steps()
        GameSounds.write_launcher()
        GameSounds.write_weapons()
        GameSounds.write_machines()
        GameSounds.write_thunder()
        GameSounds.write_motors()
        GameSounds.write_places()
        GameSounds.write_weather()
        GameSounds.write_jingles()
        GameSounds.write_music()


if __name__ == "__main__":
    GameSounds.main()
