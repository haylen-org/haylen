import math
from typing import ClassVar

from puppet_rig import PuppetRig

from haylen.core.errors.invalid_option_error import InvalidOptionError


class PuppetClips:
    """The clips of the cutout puppet. The feet follow paths over the ground, from which the thighs, the shins and the feet take their turns, so a foot that stands never slides, and everything else follows the steps and the breath. Each clip holds its values at even times, close enough that the straight way between them shows no corner."""

    SAMPLES = 16
    # The walk carries the puppet this many units a second, and a foot stands for this share of a cycle.
    WALK_SPEED = 115
    WALK_DURATION = 0.8
    STANCE = 0.6
    # Where a foot meets the ground in front of its hip, and how much higher than its way it swings.
    CONTACT = 18
    LIFT = 7
    CROUCH = 4.6
    IDLE_DURATION = 3.2
    # Where the feet stand from the middle of the hips.
    STAND: ClassVar[dict[str, float]] = {"front": -13, "back": 9}
    IDLE_CROUCH = 1.2
    WAVE_DURATION = 0.8
    FLAP_DURATION = 1.6

    def __init__(self, rig: PuppetRig) -> None:
        self.rig = rig

    @staticmethod
    def wave(phase: float, shift: float = 0.0) -> float:
        """Returns a cosine over one cycle that peaks once `shift` of the cycle passed."""
        return math.cos(2 * math.pi * (phase - shift))

    @staticmethod
    def ease(progress: float) -> float:
        progress = min(1.0, max(0.0, progress))
        return progress * progress * (3 - 2 * progress)

    def times(self, duration: float) -> list[tuple[float, float]]:
        """Returns the phase and the time of each sample of a clip."""
        return [(index / self.SAMPLES, round(duration * index / self.SAMPLES, 4)) for index in range(self.SAMPLES + 1)]

    @staticmethod
    def rotations(keys: list[tuple[float, float]]) -> dict:
        return {"rotate": [{"time": time, "value": round(value, 2)} for time, value in keys]}

    @staticmethod
    def moves(keys: list[tuple[float, float, float]], kind: str = "translate") -> dict:
        return {kind: [{"time": time, "x": round(x, 3), "y": round(y, 3)} for time, x, y in keys]}

    def leg(self, side: str, ankle: tuple[float, float], turn: float, drop: float) -> tuple[float, float, float]:
        """Returns the turns of the thigh, the shin and the foot from their rest that bring the ankle to a place under hips lowered by `drop`, with the knee in front and the foot turned by `turn`."""
        rig = self.rig
        x, y = ankle[0] - rig.HIPS[side], ankle[1] + rig.hip - drop
        distance = math.hypot(x, y)
        if distance > rig.thigh + rig.shin:
            raise InvalidOptionError(f"The {side} leg is too short by {distance - rig.thigh - rig.shin:.1f} units. Bring its foot closer to the hips or lower them.")

        toward = math.atan2(y, x)
        at_hip = math.acos((rig.thigh**2 + distance**2 - rig.shin**2) / (2 * rig.thigh * distance))
        at_knee = math.acos((rig.thigh**2 + rig.shin**2 - distance**2) / (2 * rig.thigh * rig.shin))
        thigh, shin = math.degrees(toward - at_hip) - 90, 180 - math.degrees(at_knee)
        return thigh, shin, turn - thigh - shin

    def legs(self, poses: dict[str, list[tuple[float, tuple[float, float, float]]]]) -> dict:
        """Returns the timelines of the legs from the turns of each one at each time."""
        return {f"{side}{bone}": self.rotations([(time, turns[index]) for time, turns in keys]) for side, keys in poses.items() for index, bone in enumerate(("Thigh", "Shin", "Foot"))}

    def rolled(self, x: float, turn: float) -> tuple[float, float]:
        """Returns where the ankle is while the foot rolls over its heel or its ball by `turn`, with `x` the place of the ankle over a flat foot."""
        pivot = self.rig.ball if turn > 0 else -self.rig.heel
        cosine, sine = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        return x + pivot - pivot * cosine + self.rig.ankle * sine, -pivot * sine - self.rig.ankle * cosine

    def step(self, phase: float) -> tuple[tuple[float, float], float]:
        """Returns the ankle and the turn of a foot of the walk: it meets the ground with its heel, rolls flat, holds the ground, rises over its ball and swings to the next contact."""
        stride = self.WALK_SPEED * self.WALK_DURATION * self.STANCE
        contact, leave = self.rolled(self.CONTACT, -20), self.rolled(self.CONTACT - stride, 42)
        if phase <= self.STANCE:
            share = phase / self.STANCE
            turn = -20 * (1 - self.ease(share / 0.2)) + 42 * self.ease((share - 0.55) / 0.45)
            return self.rolled(self.CONTACT - stride * share, turn), turn

        share = (phase - self.STANCE) / (1 - self.STANCE)
        forward = self.ease(share)
        lift = self.LIFT * math.sin(math.pi * share)
        turn = 42 + 10 * math.sin(math.pi * min(1.0, share / 0.4)) - 62 * self.ease(share / 0.9)
        return (leave[0] + (contact[0] - leave[0]) * forward, leave[1] + (contact[1] - leave[1]) * forward - lift), turn

    def walk(self) -> dict:
        """Returns the walk: the near heel meets the ground at its start and the far one half a cycle later, the body is lowest right after each contact and highest as the legs pass, and each arm swings against the leg of its side."""
        wave, times = self.wave, self.times(self.WALK_DURATION)
        drops = [(time, self.CROUCH + 1.9 * wave(2 * phase, 0.2)) for phase, time in times]
        legs = {"front": [], "back": []}
        for side, shift in (("front", 0.0), ("back", 0.5)):
            for (phase, time), (_, drop) in zip(times, drops, strict=True):
                ankle, turn = self.step((phase + shift) % 1)
                legs[side].append((time, self.leg(side, ankle, turn, drop)))

        bones = {
            "hip": self.moves([(time, 0, drop) for time, drop in drops]),
            "torso": self.rotations([(time, 4 + 1.2 * wave(2 * phase, 0.1)) for phase, time in times]),
            "head": self.rotations([(time, -3 - 1.6 * wave(2 * phase, 0.24)) for phase, time in times]),
            "cape": self.rotations([(time, 13 + 3 * wave(2 * phase, 0.4)) for phase, time in times]),
            **self.legs(legs),
        }
        for side, shift in (("front", 0.0), ("back", 0.5)):
            bones[f"{side}Upper"] = self.rotations([(time, 2 + 27 * wave(phase + shift, 0.02)) for phase, time in times])
            bones[f"{side}Fore"] = self.rotations([(time, -30 + 16 * wave(phase + shift, 0.1)) for phase, time in times])
            bones[f"{side}Hand"] = self.rotations([(time, -4 + 9 * wave(phase + shift, 0.2)) for phase, time in times])
        fists = {f"{side}Hand": {"attachment": [{"time": 0, "name": "fist"}]} for side in ("front", "back")}
        return {
            "duration": self.WALK_DURATION,
            "bones": bones,
            "slots": fists,
            "events": [{"time": 0.0, "name": "step", "data": "front"}, {"time": self.WALK_DURATION / 2, "name": "step", "data": "back"}],
        }

    def idle(self) -> dict:
        """Returns the idle: the chest fills and sinks over planted feet, the head, the arms and the hands follow it one after the other, and the eyes blink once."""
        wave, times = self.wave, self.times(self.IDLE_DURATION)
        drops = [(time, self.IDLE_CROUCH + 0.7 * wave(phase)) for phase, time in times]
        legs = {side: [(time, self.leg(side, (x, -self.rig.ankle), 0, drop)) for time, drop in drops] for side, x in self.STAND.items()}
        bones = {
            "hip": self.moves([(time, 0, drop) for time, drop in drops]),
            "torso": {
                **self.rotations([(time, 0.9 * wave(phase, 0.04)) for phase, time in times]),
                **self.moves([(time, 1 - 0.006 * wave(phase), 1 - 0.012 * wave(phase)) for phase, time in times], "scale"),
            },
            "head": self.rotations([(time, 1.8 * wave(phase, 0.14)) for phase, time in times]),
            "cape": self.rotations([(time, 1 + 1.2 * wave(phase, 0.25)) for phase, time in times]),
            **self.legs(legs),
        }
        for side, open_by in (("front", 9), ("back", -7)):
            bones[f"{side}Upper"] = self.rotations([(time, open_by - 1.6 * wave(phase, 0.08)) for phase, time in times])
            bones[f"{side}Fore"] = self.rotations([(time, -17 + 2.4 * wave(phase, 0.16)) for phase, time in times])
            bones[f"{side}Hand"] = self.rotations([(time, -3 + 3 * wave(phase, 0.24)) for phase, time in times])
        blink = [{"time": 0, "name": "head"}, {"time": 2.3, "name": "blink"}, {"time": 2.42, "name": "head"}]
        return {"duration": self.IDLE_DURATION, "bones": bones, "slots": {"head": {"attachment": blink}}}

    def greeting(self) -> dict:
        """Returns the wave of the far arm, raised in front of the puppet beside its face, whose hand trails the forearm."""
        wave, times = self.wave, self.times(self.WAVE_DURATION)
        bones = {
            "backUpper": self.rotations([(time, -92 + 4 * wave(phase)) for phase, time in times]),
            "backFore": self.rotations([(time, -55 + 18 * wave(phase, 0.06)) for phase, time in times]),
            "backHand": self.rotations([(time, 2 + 13 * wave(phase, 0.2)) for phase, time in times]),
        }
        return {"duration": self.WAVE_DURATION, "bones": bones, "slots": {"backHand": {"attachment": [{"time": 0, "name": "open"}]}}}

    def flap(self) -> dict:
        """Returns the flap of the cape, a wave that runs down its rows and grows toward the hem."""
        columns, rows = self.rig.CAPE_COLUMNS, self.rig.CAPE_ROWS
        keys = []
        for phase, time in self.times(self.FLAP_DURATION):
            offsets = []
            for row in range(rows + 1):
                down = row / rows
                for column in range(columns + 1):
                    swing = self.wave(phase, 0.55 * down + 0.12 * column / columns)
                    offsets += [round(5.5 * down**1.4 * swing, 2), round(1.6 * down**2 * self.wave(phase, 0.3 + 0.5 * column / columns), 2)]
            keys.append({"time": time, "offsets": offsets})
        return {"duration": self.FLAP_DURATION, "deform": {"cape": {"cape": keys}}}

    def clips(self) -> dict:
        return {"walk": self.walk(), "idle": self.idle(), "wave": self.greeting(), "flap": self.flap()}
