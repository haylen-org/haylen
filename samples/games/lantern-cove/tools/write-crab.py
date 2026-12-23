"""Writes `crab.glb`, the crab that comes out of the sand at night, into `content/models/`.

The crab is made for the game: a wide red shell with a cream belly and dark spots, eyes on stalks, six legs and two claws, the right one larger. One painted mesh bends with bones for each part, so a crab draws in one call. Run it from the repository with `uv run samples/games/lantern-cove/tools/write-crab.py`. The same run always writes the same file.
"""

import math
from pathlib import Path

from haylen_art.rig_model import RigModel


class CrabModel(RigModel):
    """Builds the mesh, the skeleton and the clips of the crab, who stands on `y` 0 and faces along `z`."""

    OUTPUT = Path(__file__).resolve().parents[1] / "content" / "models" / "crab.glb"

    BONES = (
        ("Shell", None, (0.0, 0.34, 0.0)),
        ("ClawL", "Shell", (0.30, 0.34, 0.16)),
        ("PincerL", "ClawL", (0.44, 0.38, 0.42)),
        ("ClawR", "Shell", (-0.30, 0.34, 0.16)),
        ("PincerR", "ClawR", (-0.46, 0.39, 0.44)),
        ("LegL1", "Shell", (0.32, 0.28, 0.14)),
        ("LegL2", "Shell", (0.36, 0.28, -0.02)),
        ("LegL3", "Shell", (0.32, 0.28, -0.17)),
        ("LegR1", "Shell", (-0.32, 0.28, 0.14)),
        ("LegR2", "Shell", (-0.36, 0.28, -0.02)),
        ("LegR3", "Shell", (-0.32, 0.28, -0.17)),
    )

    # The colors of the parts in sRGB, from the palette of the style guide of the game.
    RED = (0.94, 0.33, 0.25)
    DARK = (0.72, 0.18, 0.20)
    CREAM = (0.99, 0.88, 0.72)
    INK = (0.12, 0.11, 0.20)
    WHITE = (1.0, 0.98, 0.93)

    # The dark spots of the shell, each its place on the top and its radius.
    SPOTS = ((0.0, -0.05, 0.075), (0.19, 0.03, 0.05), (-0.18, 0.05, 0.06), (0.14, -0.17, 0.045), (-0.15, -0.16, 0.05))

    def __init__(self) -> None:
        super().__init__(CrabModel.BONES)

    @staticmethod
    def shell_color(position: tuple, normal: tuple) -> tuple:
        if position[1] < 0.31:
            return CrabModel.CREAM
        if position[1] < 0.335:
            return CrabModel.DARK
        spotted = any(math.hypot(position[0] - x, position[2] - z) < radius for x, z, radius in CrabModel.SPOTS)
        return CrabModel.DARK if spotted else CrabModel.RED

    @staticmethod
    def shell_point(u: float, v: float) -> tuple:
        """Returns a point of the shell: a flattened egg, wider than long, with a flatter belly and a rim."""
        x, y, z = RigModel.ellipsoid_point((0.0, 0.33, 0.0), (0.42, 0.21, 0.31), u, v)
        return (x, 0.33 + (y - 0.33) * (1.0 if y > 0.33 else 0.62), z)

    def build_shell(self) -> None:
        shell = RigModel.only("Shell")
        self.surface(32, 48, CrabModel.shell_point, CrabModel.shell_color, shell)
        for side in (1.0, -1.0):
            self.limb((side * 0.11, 0.46, 0.20), (side * 0.13, 0.60, 0.26), (0.028, 0.026), RigModel.plain(CrabModel.RED), shell, 12, 10)
            self.ellipsoid((side * 0.13, 0.64, 0.27), (0.068, 0.072, 0.068), RigModel.plain(CrabModel.WHITE), shell, 12, 16)
            self.ellipsoid((side * 0.125, 0.645, 0.322), (0.032, 0.040, 0.020), RigModel.plain(CrabModel.INK), shell, 8, 12)
            self.limb((side * 0.065, 0.688, 0.318), (side * 0.185, 0.716, 0.300), (0.017, 0.013), RigModel.plain(CrabModel.DARK), shell, 8, 8)

    def build_claw(self, side: float, suffix: str, size: float) -> None:
        shoulder, wrist = self.rest("Claw" + suffix), self.rest("Pincer" + suffix)
        claw = RigModel.only("Claw" + suffix)
        self.limb(shoulder, wrist, (0.055, 0.060), RigModel.plain(CrabModel.RED), claw, 14, 12)
        x, y, z = wrist
        self.ellipsoid((x, y, z + 0.06 * size), (0.105 * size, 0.095 * size, 0.125 * size), CrabModel.claw_color, claw, 16, 22)
        lower = [(x, y - 0.035 * size, z + 0.14 * size), (x - side * 0.01, y - 0.050 * size, z + 0.24 * size), (x - side * 0.035 * size, y - 0.015 * size, z + 0.33 * size)]
        upper = [(x, y + 0.045 * size, z + 0.12 * size), (x - side * 0.005, y + 0.105 * size, z + 0.23 * size), (x - side * 0.035 * size, y + 0.045 * size, z + 0.335 * size)]
        self.curl(lower, size, claw)
        self.curl(upper, size, RigModel.only("Pincer" + suffix))

    @staticmethod
    def claw_color(position: tuple, normal: tuple) -> tuple:
        return CrabModel.CREAM if normal[1] < -0.45 else CrabModel.RED

    def curl(self, corners: list, size: float, bones) -> None:
        """Adds a finger of a claw, a curve through three points that narrows to a cream tip."""
        points = [CrabModel.bend(corners, step / 9) for step in range(10)]
        radii = [size * (0.056 - 0.046 * (step / 9) ** 1.4) for step in range(10)]
        path = [points[0], *points, points[-1]]
        widths = [0.0, *radii, 0.0]
        frame = RigModel.frame(points[0], points[-1])
        tip = corners[2][2] - 0.085 * size
        self.surface(len(path) - 1, 12, lambda u, v: RigModel.tube_point(path, widths, frame, u, v), lambda position, normal: CrabModel.CREAM if position[2] > tip else CrabModel.RED, bones)

    @staticmethod
    def bend(corners: list, share: float) -> tuple:
        first, middle, last = corners
        rest = 1.0 - share
        return tuple(rest * rest * a + 2 * rest * share * (2 * b - (a + c) / 2) + share * share * c for a, b, c in zip(first, middle, last, strict=True))

    def build_leg(self, side: float, name: str) -> None:
        hip = self.rest(name)
        knee = (side * (abs(hip[0]) + 0.21), 0.36, hip[2] * 1.7)
        foot = (side * (abs(hip[0]) + 0.31), 0.02, hip[2] * 2.1)
        bones = RigModel.only(name)
        self.limb(hip, knee, (0.042, 0.036), RigModel.plain(CrabModel.RED), bones, 12, 10)
        self.limb(knee, foot, (0.036, 0.016), RigModel.plain(CrabModel.DARK), bones, 12, 10)

    @staticmethod
    def legs(phase: float, swing: float, lift: float) -> dict:
        """Returns the turns of the six legs, every second one half a step apart."""
        turns = {}
        for place in range(3):
            for side, suffix in ((1.0, "L"), (-1.0, "R")):
                step = phase + math.pi * ((place + (0 if side > 0 else 1)) % 2)
                up = max(math.sin(step), 0.0) * lift
                turns[f"Leg{suffix}{place + 1}"] = RigModel.turn((RigModel.Y, side * swing * math.cos(step)), (RigModel.Z, side * up))
        return turns

    @staticmethod
    def claws(raise_left: float, raise_right: float, open_left: float, open_right: float) -> dict:
        x = RigModel.X
        return {"ClawL": RigModel.turn((x, -raise_left)), "ClawR": RigModel.turn((x, -raise_right)), "PincerL": RigModel.turn((x, -open_left)), "PincerR": RigModel.turn((x, -open_right))}

    @staticmethod
    def idle(share: float) -> tuple:
        phase = 2 * math.pi * share
        snap = max(math.sin(3 * phase), 0.0) * 0.45
        turns = CrabModel.claws(0.12 * math.sin(phase), 0.12 * math.sin(phase + 1.2), snap, 0.45 - snap)
        return turns, (0.0, 0.012 * math.sin(2 * phase), 0.0)

    @staticmethod
    def scuttle(share: float) -> tuple:
        phase = 2 * math.pi * share
        turns = CrabModel.legs(phase, 0.32, 0.45) | CrabModel.claws(0.25, 0.25, 0.2 + 0.2 * math.sin(phase), 0.2 - 0.2 * math.sin(phase))
        turns["Shell"] = RigModel.turn((RigModel.Z, 0.05 * math.sin(phase)))
        return turns, (0.0, 0.025 * abs(math.sin(phase)), 0.0)

    @staticmethod
    def strike(share: float) -> tuple:
        """Both claws rise wide open for half of the clip, a warning that a person has the time to see, then slam down and close."""
        lift = RigModel.keys(((0.0, 0.0), (0.40, 1.0), (0.58, 1.0), (0.68, -0.35), (0.80, -0.35), (1.0, 0.0)), share)
        gape = RigModel.keys(((0.0, 0.1), (0.40, 0.7), (0.60, 0.7), (0.70, 0.0), (1.0, 0.1)), share)
        turns = CrabModel.claws(1.05 * lift, 1.05 * lift, gape, gape)
        turns["Shell"] = RigModel.turn((RigModel.X, -0.30 * lift))
        return turns, (0.0, 0.05 * max(lift, 0.0), 0.10 * min(lift, 0.0) * -1.0)

    @staticmethod
    def tumble(share: float) -> tuple:
        """The crab rolls onto its back and its legs curl over its belly."""
        roll = RigModel.keys(((0.0, 0.0), (0.55, 1.0), (1.0, 1.0)), share)
        hop = math.sin(math.pi * min(share / 0.55, 1.0))
        turns = CrabModel.legs(0.0, 0.0, 0.0)
        for name in turns:
            turns[name] = RigModel.turn((RigModel.Z, (-0.8 if "L" in name[3:] else 0.8) * roll))
        turns["Shell"] = RigModel.turn((RigModel.X, -math.pi * roll))
        return turns, (0.0, 0.45 * hop - 0.02 * roll, -0.15 * roll)

    @staticmethod
    def main() -> None:
        model = CrabModel()
        model.build_shell()
        model.build_claw(1.0, "L", 0.85)
        model.build_claw(-1.0, "R", 1.15)
        for name, _, place in CrabModel.BONES:
            if name.startswith("Leg"):
                model.build_leg(1.0 if place[0] > 0 else -1.0, name)
        clips = [("idle", 2.4, True, model.idle), ("scuttle", 0.4, True, model.scuttle), ("strike", 1.0, False, model.strike), ("tumble", 0.6, False, model.tumble)]
        data = model.rigged_glb("Crab", clips)
        CrabModel.OUTPUT.write_bytes(data)
        print(f"Wrote `{CrabModel.OUTPUT.name}` with {len(data)} bytes.")


if __name__ == "__main__":
    CrabModel.main()
