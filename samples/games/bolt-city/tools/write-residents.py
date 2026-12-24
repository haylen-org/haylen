"""Writes the people of the city, one file for each, into `content/models/people/`: a baker, a student, a gardener and a sailor.

They share the skeleton and the clips of the mechanic, and none of them wears the yellow that belongs to what the player uses. Run it from the repository with `uv run samples/games/bolt-city/tools/write-residents.py`. The same run always writes the same files.
"""

import math
from pathlib import Path
from typing import ClassVar

from haylen_art.figure_model import FigureModel


class ResidentModel(FigureModel):
    """Builds a resident from the colors and the kinds of its clothes and of its hair."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models" / "people"

    CREAM = (0.99, 0.92, 0.77)
    WHITE = (0.96, 0.96, 0.98)
    CORAL = (0.95, 0.45, 0.42)
    PLUM = (0.52, 0.33, 0.62)
    LEAF = (0.38, 0.66, 0.36)
    BLUE = (0.25, 0.47, 0.82)
    SAND = (0.87, 0.77, 0.58)
    NAVY = (0.20, 0.23, 0.42)

    # What each resident wears: the colors of the top, of its hem and of the legs, the head, and the length of the top from the ground.
    RESIDENTS: ClassVar[dict[str, dict]] = {
        "baker": {
            "SLEEVE": WHITE,
            "CUFF": CORAL,
            "TROUSERS": (0.42, 0.45, 0.58),
            "HEM": CORAL,
            "HAIR": (0.72, 0.42, 0.20),
            "SKIN": (0.99, 0.82, 0.68),
            "BOOT": (0.55, 0.36, 0.26),
            "head": "toque",
            "hem": 0.36,
        },
        "student": {
            "SLEEVE": PLUM,
            "CUFF": CREAM,
            "TROUSERS": NAVY,
            "HEM": CREAM,
            "HAIR": (0.16, 0.12, 0.16),
            "SKIN": (0.62, 0.42, 0.30),
            "CHEEK": (0.70, 0.36, 0.30),
            "BOOT": (0.93, 0.93, 0.96),
            "head": "puffs",
            "hem": 0.42,
        },
        "gardener": {"SLEEVE": SAND, "CUFF": LEAF, "TROUSERS": LEAF, "HEM": LEAF, "HAIR": (0.80, 0.80, 0.84), "SKIN": (0.93, 0.70, 0.52), "BOOT": (0.36, 0.46, 0.32), "head": "straw", "hem": 0.40},
        "sailor": {"SLEEVE": BLUE, "CUFF": WHITE, "TROUSERS": WHITE, "HEM": WHITE, "HAIR": (0.62, 0.24, 0.14), "SKIN": (0.98, 0.78, 0.60), "BOOT": NAVY, "head": "bun", "hem": 0.42},
    }

    def __init__(self, look: dict) -> None:
        super().__init__()
        self.look = look
        for name, color in look.items():
            if name.isupper():
                setattr(self, name, color)

    def build_top(self) -> None:
        """A loose top that ends over the legs with a hem of its own color."""
        low = self.look["hem"]
        profile = [(low + 0.07, 0.0), (low + 0.06, 0.14), (low + 0.005, 0.222), (low, 0.236), (low + 0.01, 0.246), (low + 0.045, 0.244), (low + 0.049, 0.240)]
        start = low + 0.049
        profile += [(start + (0.74 - start) * step / 6, 0.240 - 0.040 * step / 6) for step in range(1, 7)]
        profile += [(0.81, 0.186), (0.87, 0.155), (0.91, 0.115), (0.93, 0.0)]
        self.revolve(profile, lambda position, normal: self.HEM if position[1] < low + 0.047 else self.SLEEVE, self.torso_bones, 32, lambda point: (point[0], point[1], point[2] * 0.86))
        collar = [(0.845, 0.150), (0.885, 0.168), (0.905, 0.150), (0.885, 0.120), (0.845, 0.150)]
        self.surface(4, 28, lambda u, v: FigureModel.profile_point(collar, u, v), FigureModel.plain(self.HEM), FigureModel.only("Spine"))

    @staticmethod
    def hair_point(u: float, v: float) -> tuple:
        """Returns a point of the hair, a shell over the head from the crown down to a line that runs over the forehead, in front of the ears and around the neck, where it turns into the head."""
        angle = 2.0 * math.pi * v
        front = 0.5 + 0.5 * math.cos(angle)
        line = 2.15 - 0.55 * FigureModel.smooth(0.15, 0.55, front) - 0.62 * FigureModel.smooth(0.55, 0.95, front)
        share = min(u / 0.8, 1.0)
        inner = max(u - 0.8, 0.0) / 0.2
        size = 1.085 + 0.02 * math.sin(math.pi * share) - 0.045 * FigureModel.smooth(0.8, 1.0, share) - 1.04 * inner
        polar = line * share
        return (0.245 * size * math.sin(polar) * math.sin(angle), 1.13 + 0.225 * size * math.cos(polar), 0.23 * size * math.sin(polar) * math.cos(angle))

    def build_hair(self) -> None:
        self.surface(20, 40, ResidentModel.hair_point, FigureModel.plain(self.HAIR), FigureModel.only("Head"))

    def build_toque(self) -> None:
        """The hat of a baker: a straight band under a puffed crown."""
        head = FigureModel.only("Head")
        self.revolve([(1.27, 0.0), (1.265, 0.20), (1.27, 0.222), (1.36, 0.215), (1.37, 0.20), (1.37, 0.0)], FigureModel.plain(self.CORAL), head, 32)
        self.surface(16, 40, lambda u, v: ResidentModel.puff(u, v), FigureModel.two_tone(self.WHITE, (0.80, 0.82, 0.90), -0.2), head)

    @staticmethod
    def puff(u: float, v: float) -> tuple:
        x, y, z = FigureModel.ellipsoid_point((0.0, 1.45, 0.0), (0.262, 0.125, 0.262), u, v)
        fold = 1.0 + 0.045 * math.cos(16 * math.pi * v) * math.sin(math.pi * u)
        return (x * fold, y, z * fold)

    def build_puffs(self) -> None:
        self.build_hair()
        for side in (1.0, -1.0):
            self.ellipsoid((side * 0.235, 1.315, -0.05), (0.115, 0.115, 0.110), FigureModel.plain(self.HAIR), FigureModel.only("Head"), 14, 20)
            self.ellipsoid((side * 0.175, 1.265, -0.03), (0.055, 0.055, 0.055), FigureModel.plain(self.CORAL), FigureModel.only("Head"), 8, 12)

    def build_straw(self) -> None:
        """A wide hat of straw with a green band."""
        self.build_hair()
        hat = [
            (1.268, 0.0),
            (1.27, 0.24),
            (1.255, 0.36),
            (1.25, 0.405),
            (1.262, 0.41),
            (1.275, 0.38),
            (1.290, 0.275),
            (1.300, 0.262),
            (1.335, 0.258),
            (1.340, 0.254),
            (1.38, 0.235),
            (1.415, 0.17),
            (1.43, 0.08),
            (1.432, 0.0),
        ]
        self.revolve(hat, self.straw_color, FigureModel.only("Head"), 40)

    def straw_color(self, position: tuple, normal: tuple) -> tuple:
        return self.LEAF if 1.295 < position[1] < 1.338 and math.hypot(position[0], position[2]) < 0.27 else self.SAND

    def build_bun(self) -> None:
        """Hair pulled up into a bun with a white ribbon."""
        self.build_hair()
        head = FigureModel.only("Head")
        self.ellipsoid((0.0, 1.415, -0.06), (0.110, 0.095, 0.110), FigureModel.plain(self.HAIR), head, 14, 20)
        self.ellipsoid((0.0, 1.365, -0.045), (0.082, 0.022, 0.082), FigureModel.plain(self.WHITE), head, 8, 18)

    @staticmethod
    def wave(share: float) -> tuple:
        """One arm waves over the head."""
        sway = math.sin(4 * math.pi * share)
        turns = FigureModel.arms(1.15, 0.05, 0.05)
        turns["UpperArmR"] = FigureModel.turn((FigureModel.Z, -0.75))
        turns["ForearmR"] = FigureModel.turn((FigureModel.Z, -0.55 + 0.35 * sway))
        turns["Head"] = FigureModel.turn((FigureModel.Z, 0.08 * sway))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def cower(share: float) -> tuple:
        """A scared person crouches with both hands on the head."""
        shake = math.sin(8 * math.pi * share)
        turns = FigureModel.legs(1.10, 1.10, 1.65, 1.65)
        turns |= {"UpperArmL": FigureModel.turn((FigureModel.Y, -0.55), (FigureModel.Z, 0.75)), "UpperArmR": FigureModel.turn((FigureModel.Y, 0.55), (FigureModel.Z, -0.75))}
        turns |= {"ForearmL": FigureModel.turn((FigureModel.Z, 1.75)), "ForearmR": FigureModel.turn((FigureModel.Z, -1.75))}
        turns["Spine"] = FigureModel.turn((FigureModel.X, 0.35 + 0.02 * shake))
        turns["Head"] = FigureModel.turn((FigureModel.X, 0.25), (FigureModel.Y, 0.04 * shake))
        return turns, (0.0, -0.13, 0.0)

    @staticmethod
    def write(name: str) -> None:
        model = ResidentModel(ResidentModel.RESIDENTS[name])
        model.build_top()
        model.build_face()
        getattr(model, "build_" + model.look["head"])()
        model.build_limbs()
        clips = [("idle", 3.0, True, model.idle), ("walk", 0.9, True, model.walk), ("run", 0.6, True, model.run), ("wave", 1.6, True, model.wave), ("cower", 1.0, True, model.cower)]
        data = model.rigged_glb(name.capitalize(), clips)
        (ResidentModel.FOLDER / f"{name}.glb").write_bytes(data)
        print(f"Wrote `{name}.glb` with {len(data)} bytes.")

    @staticmethod
    def main() -> None:
        for name in ResidentModel.RESIDENTS:
            ResidentModel.write(name)


if __name__ == "__main__":
    ResidentModel.main()
