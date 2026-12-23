"""Writes `lamplighter.glb`, the character that the person plays, into `content/models/`.

The lamplighter is made for the game in the proportions of the family of Tiny Island: a head and a hat of about 40 percent of the height, small round hands and short legs. A yellow coat with a cream hem and a hat with a wide brim read from far away over the green and the blue of the island, by day and by night. One painted mesh bends with fifteen bones, whose thighs, shins and feet let the engine stand each foot on the ground. Run it from the repository with `uv run samples/games/lantern-cove/tools/write-lamplighter.py`. The same run always writes the same file.
"""

import math
from pathlib import Path

from rig_model import RigModel


class LamplighterModel(RigModel):
    """Builds the mesh, the skeleton and the clips of the lamplighter, who stands on `y` 0 and faces along `z`."""

    OUTPUT = Path(__file__).resolve().parents[1] / "content" / "models" / "lamplighter.glb"

    BONES = (
        ("Hips", None, (0.0, 0.50, 0.0)),
        ("Spine", "Hips", (0.0, 0.64, 0.0)),
        ("Head", "Spine", (0.0, 0.92, 0.0)),
        ("UpperArmL", "Spine", (0.17, 0.80, 0.0)),
        ("ForearmL", "UpperArmL", (0.34, 0.80, 0.0)),
        ("HandL", "ForearmL", (0.49, 0.80, 0.0)),
        ("UpperArmR", "Spine", (-0.17, 0.80, 0.0)),
        ("ForearmR", "UpperArmR", (-0.34, 0.80, 0.0)),
        ("HandR", "ForearmR", (-0.49, 0.80, 0.0)),
        ("ThighL", "Hips", (0.11, 0.48, 0.0)),
        ("ShinL", "ThighL", (0.11, 0.29, 0.015)),
        ("FootL", "ShinL", (0.11, 0.09, 0.0)),
        ("ThighR", "Hips", (-0.11, 0.48, 0.0)),
        ("ShinR", "ThighR", (-0.11, 0.29, 0.015)),
        ("FootR", "ShinR", (-0.11, 0.09, 0.0)),
    )

    # The colors of the parts in sRGB, from the palette of the style guide of the game.
    COAT = (1.0, 0.76, 0.22)
    COAT_DARK = (0.90, 0.58, 0.14)
    CREAM = (0.99, 0.92, 0.77)
    NAVY = (0.22, 0.25, 0.42)
    BOOT = (0.48, 0.29, 0.19)
    SOLE = (0.25, 0.16, 0.13)
    SKIN = (0.98, 0.78, 0.60)
    CHEEK = (0.98, 0.58, 0.50)
    INK = (0.12, 0.11, 0.20)
    HAIR = (0.55, 0.28, 0.16)

    def __init__(self) -> None:
        super().__init__(LamplighterModel.BONES)

    # The profile of the cuff of a boot, pairs of a height and a radius.
    CUFF = ((0.07, 0.0), (0.07, 0.074), (0.15, 0.078), (0.165, 0.084), (0.175, 0.092), (0.205, 0.092), (0.215, 0.084), (0.215, 0.0))

    @staticmethod
    def coat_color(position: tuple, normal: tuple) -> tuple:
        """The coat is yellow over a cream hem, with a darker seam where it closes in front."""
        if position[1] < 0.42:
            return LamplighterModel.CREAM
        if position[1] < 0.80 and normal[2] > 0.3 and abs(position[0]) < 0.02:
            return LamplighterModel.COAT_DARK
        return LamplighterModel.COAT

    @staticmethod
    def coat_bones(position: tuple) -> list:
        spine = RigModel.smooth(0.52, 0.74, position[1])
        return [("Hips", 1.0 - spine), ("Spine", spine)]

    def build_coat(self) -> None:
        profile = [(0.45, 0.0), (0.43, 0.14), (0.37, 0.235), (0.365, 0.25), (0.375, 0.262), (0.415, 0.257), (0.422, 0.255), (0.50, 0.232), (0.58, 0.212)]
        profile += [(0.66, 0.204), (0.74, 0.200), (0.81, 0.186), (0.87, 0.155), (0.91, 0.115), (0.93, 0.0)]
        self.revolve(profile, LamplighterModel.coat_color, LamplighterModel.coat_bones, 32, lambda point: (point[0], point[1], point[2] * 0.86))
        for height in (0.52, 0.63, 0.74):
            self.ellipsoid((0.06, height, 0.172 + (0.63 - height) * 0.11), (0.022, 0.022, 0.014), RigModel.plain(LamplighterModel.INK), LamplighterModel.coat_bones, 6, 10)

    @staticmethod
    def face_color(position: tuple, normal: tuple) -> tuple:
        """The face is warm skin with a cheek on each side, in front of short hair."""
        if position[2] < -0.02 and position[1] < 1.2:
            return LamplighterModel.HAIR
        for side in (1.0, -1.0):
            if math.dist(position, (side * 0.135, 1.06, 0.185)) < 0.050:
                return LamplighterModel.CHEEK
        return LamplighterModel.SKIN

    @staticmethod
    def brim(point: tuple) -> tuple:
        """Stretches the brim of the hat down the neck and lifts it over the eyes, and tilts the whole hat back a little."""
        x, y, z = point
        reach = math.hypot(x, z)
        if reach > 0.27 and y < 1.27:
            share = (reach - 0.27) / 0.12
            back = max(-z / reach, 0.0)
            z *= 1.0 + 0.28 * share * back
            y += share * (0.055 - 0.12 * back)
        return (x, y - (z * 0.10), z)

    def build_head(self) -> None:
        head = RigModel.only("Head")
        self.ellipsoid((0.0, 1.13, 0.0), (0.245, 0.225, 0.23), LamplighterModel.face_color, head, 28, 40)
        for side in (1.0, -1.0):
            self.ellipsoid((side * 0.088, 1.118, 0.207), (0.032, 0.044, 0.026), RigModel.plain(LamplighterModel.INK), head, 8, 12)
            self.ellipsoid((side * 0.080, 1.135, 0.231), (0.010, 0.012, 0.007), RigModel.plain(LamplighterModel.CREAM), head, 6, 8)
        self.ellipsoid((0.0, 1.072, 0.228), (0.026, 0.022, 0.022), RigModel.plain(LamplighterModel.CHEEK), head, 8, 10)

        hat = [(1.21, 0.0), (1.215, 0.20), (1.205, 0.30), (1.195, 0.37), (1.202, 0.39), (1.217, 0.385), (1.232, 0.32), (1.245, 0.268), (1.255, 0.262)]
        hat += [(1.275, 0.261), (1.283, 0.260), (1.34, 0.248), (1.40, 0.215), (1.45, 0.155), (1.475, 0.08), (1.48, 0.0)]
        self.revolve(hat, LamplighterModel.hat_color, head, 36, LamplighterModel.brim)

    @staticmethod
    def hat_color(position: tuple, normal: tuple) -> tuple:
        """The hat is yellow with a navy band over its brim and a darker lining under it."""
        height, reach = position[1] + position[2] * 0.10, math.hypot(position[0], position[2])
        if normal[1] < -0.4 and reach < 0.40 and height < 1.235:
            return LamplighterModel.COAT_DARK
        return LamplighterModel.NAVY if 1.244 < height < 1.279 and reach < 0.28 else LamplighterModel.COAT

    def arm_bones(self, side: str):
        upper, lower = "UpperArm" + side, "Forearm" + side
        elbow = abs(self.rest(lower)[0])
        return lambda position: LamplighterModel.joint(upper, lower, RigModel.smooth(elbow - 0.05, elbow + 0.05, abs(position[0])))

    @staticmethod
    def joint(upper: str, lower: str, share: float) -> list:
        return [(upper, 1.0 - share), (lower, share)]

    def build_arm(self, side: float, suffix: str) -> None:
        height = 0.80
        bones = self.arm_bones(suffix)
        self.limb((side * 0.13, height, 0.0), (side * 0.43, height, 0.0), (0.075, 0.066), RigModel.plain(LamplighterModel.COAT), bones, 28, 16)
        self.limb((side * 0.425, height, 0.0), (side * 0.455, height, 0.0), (0.072, 0.072), RigModel.plain(LamplighterModel.CREAM), bones, 12, 16)
        self.ellipsoid((side * 0.535, height, 0.0), (0.075, 0.068, 0.072), RigModel.plain(LamplighterModel.SKIN), RigModel.only("Hand" + suffix), 12, 16)

    def leg_bones(self, side: str):
        return lambda position: LamplighterModel.joint("Thigh" + side, "Shin" + side, 1.0 - RigModel.smooth(0.25, 0.33, position[1]))

    def build_leg(self, side: float, suffix: str) -> None:
        x = side * 0.11
        self.limb((x, 0.47, 0.0), (x, 0.16, 0.0), (0.088, 0.070), RigModel.plain(LamplighterModel.NAVY), self.leg_bones(suffix), 28, 16)
        shin = RigModel.only("Shin" + suffix)
        self.revolve(LamplighterModel.CUFF, LamplighterModel.boot_color, shin, 18, lambda point: (point[0] + x, point[1], point[2]))
        self.surface(16, 22, lambda u, v: LamplighterModel.boot_point(x, u, v), LamplighterModel.boot_color, RigModel.only("Foot" + suffix))

    @staticmethod
    def boot_point(x: float, u: float, v: float) -> tuple:
        """Returns a point of a boot: an egg longer toward the toes and flat under its sole."""
        px, py, pz = RigModel.ellipsoid_point((x, 0.055, 0.03), (0.088, 0.10, 0.145), u, v)
        return (px, max(py, 0.0), pz)

    @staticmethod
    def boot_color(position: tuple, normal: tuple) -> tuple:
        return LamplighterModel.SOLE if position[1] < 0.028 else LamplighterModel.BOOT

    @staticmethod
    def arms(down: float, swing_left: float = 0.0, swing_right: float = 0.0, bend: float = 0.35) -> dict:
        """Returns the turns of both arms, lowered from the pose of a T by `down` radians, swung forward and bent at the elbows."""
        x, y, z = RigModel.X, RigModel.Y, RigModel.Z
        return {
            "UpperArmL": RigModel.turn((x, -swing_left), (z, -down)),
            "UpperArmR": RigModel.turn((x, -swing_right), (z, down)),
            "ForearmL": RigModel.turn((y, -bend)),
            "ForearmR": RigModel.turn((y, bend)),
        }

    @staticmethod
    def reach(forward: float, down: float, bend: float) -> dict:
        """Returns the turns of both arms, turned from the sides to the front by `forward` radians and lowered by `down`."""
        y, z = RigModel.Y, RigModel.Z
        return {
            "UpperArmL": RigModel.turn((y, -forward), (z, -down)),
            "UpperArmR": RigModel.turn((y, forward), (z, down)),
            "ForearmL": RigModel.turn((y, -bend)),
            "ForearmR": RigModel.turn((y, bend)),
        }

    @staticmethod
    def legs(left: float, right: float, left_knee: float, right_knee: float) -> dict:
        """Returns the turns of both legs, each thigh swung forward and each knee bent back, with the feet kept level."""
        x = RigModel.X
        return {
            "ThighL": RigModel.turn((x, -left)),
            "ThighR": RigModel.turn((x, -right)),
            "ShinL": RigModel.turn((x, left_knee)),
            "ShinR": RigModel.turn((x, right_knee)),
            "FootL": RigModel.turn((x, (left - left_knee) * 0.7)),
            "FootR": RigModel.turn((x, (right - right_knee) * 0.7)),
        }

    @staticmethod
    def idle(share: float) -> tuple:
        breath = math.sin(2 * math.pi * share)
        turns = LamplighterModel.arms(1.15 + 0.03 * breath, 0.05, 0.05)
        turns["Spine"] = RigModel.turn((RigModel.X, 0.03 * breath))
        turns["Head"] = RigModel.turn((RigModel.Y, 0.16 * math.sin(2 * math.pi * share + 0.6)), (RigModel.X, -0.02 * breath))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def run(share: float) -> tuple:
        phase = 2 * math.pi * share
        stride = math.sin(phase)
        turns = LamplighterModel.arms(1.05, -0.75 * stride, 0.75 * stride, 0.95)
        turns |= LamplighterModel.legs(0.80 * stride + 0.12, -0.80 * stride + 0.12, 0.25 + 0.75 * max(math.cos(phase), 0.0), 0.25 + 0.75 * max(-math.cos(phase), 0.0))
        turns["Hips"] = RigModel.turn((RigModel.X, 0.10), (RigModel.Y, 0.14 * stride))
        turns["Spine"] = RigModel.turn((RigModel.X, 0.08), (RigModel.Y, -0.26 * stride))
        turns["Head"] = RigModel.turn((RigModel.X, -0.14), (RigModel.Y, 0.12 * stride))
        return turns, (0.0, 0.035 * abs(math.cos(phase)) - 0.03, 0.0)

    @staticmethod
    def leap(share: float) -> tuple:
        sway = math.sin(2 * math.pi * share)
        turns = LamplighterModel.arms(0.35 + 0.08 * sway, 0.3, 0.3, 0.3)
        turns |= LamplighterModel.legs(0.75, 0.05, 1.05, 0.55)
        turns["Spine"] = RigModel.turn((RigModel.X, 0.10))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def swim(share: float) -> tuple:
        phase = 2 * math.pi * share
        stroke = math.sin(phase)
        turns = LamplighterModel.reach(0.85 + 0.55 * math.cos(phase), 0.15 + 0.15 * stroke, 0.30)
        turns |= LamplighterModel.legs(0.35 * stroke, -0.35 * stroke, 0.45, 0.45)
        turns["Hips"] = RigModel.turn((RigModel.X, 0.45))
        turns["Head"] = RigModel.turn((RigModel.X, -0.40))
        return turns, (0.0, 0.03 * stroke, 0.0)

    @staticmethod
    def sit(share: float) -> tuple:
        breath = math.sin(2 * math.pi * share)
        turns = LamplighterModel.arms(0.95, 0.65, 0.65, 0.55)
        turns |= LamplighterModel.legs(1.35, 1.35, 1.25, 1.25)
        turns["Spine"] = RigModel.turn((RigModel.X, 0.04 + 0.03 * breath))
        return turns, (0.0, -0.20, 0.0)

    @staticmethod
    def carry(share: float) -> tuple:
        """Both arms reach forward around a barrel that the person holds before the chest."""
        turns = LamplighterModel.reach(0.95, 0.30, 0.55)
        turns["Spine"] = RigModel.turn((RigModel.X, -0.10 + 0.01 * math.sin(2 * math.pi * share)))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def strike(share: float) -> tuple:
        """The right arm lifts the pole behind the shoulder, swings it across the front and comes back."""
        swing = RigModel.keys(((0.0, 0.0), (0.28, -1.0), (0.52, 1.0), (0.68, 0.9), (1.0, 0.0)), share)
        lift = RigModel.keys(((0.0, 0.0), (0.28, 1.0), (0.52, 0.55), (1.0, 0.0)), share)
        turns = LamplighterModel.arms(1.15 - 0.75 * lift, 0.3 * lift, 0.35 + 0.95 * max(swing, 0.0) + 0.5 * lift, 0.35)
        turns["UpperArmR"] = RigModel.multiply(RigModel.turn((RigModel.Y, 0.9 * swing)), turns["UpperArmR"])
        turns["Spine"] = RigModel.turn((RigModel.Y, 0.55 * swing), (RigModel.X, 0.10 * lift))
        turns["Head"] = RigModel.turn((RigModel.Y, -0.35 * swing))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def cheer(share: float) -> tuple:
        phase = 2 * math.pi * share
        hop = abs(math.sin(phase))
        turns = LamplighterModel.arms(-0.85 + 0.2 * math.sin(2 * phase), 0.1, 0.1, 0.2)
        turns |= LamplighterModel.legs(0.35 * hop, 0.35 * hop, 0.7 * hop, 0.7 * hop)
        turns["Head"] = RigModel.turn((RigModel.X, -0.18))
        return turns, (0.0, 0.10 * hop, 0.0)

    @staticmethod
    def main() -> None:
        model = LamplighterModel()
        model.build_coat()
        model.build_head()
        for side, suffix in ((1.0, "L"), (-1.0, "R")):
            model.build_arm(side, suffix)
            model.build_leg(side, suffix)
        clips = [("idle", 3.0, True, model.idle), ("run", 0.6, True, model.run), ("leap", 0.8, True, model.leap), ("swim", 1.2, True, model.swim)]
        clips += [("sit", 3.0, True, model.sit), ("carry", 2.0, True, model.carry), ("strike", 0.5, False, model.strike), ("cheer", 0.8, True, model.cheer)]
        data = model.rigged_glb("Lamplighter", clips)
        LamplighterModel.OUTPUT.write_bytes(data)
        print(f"Wrote `{LamplighterModel.OUTPUT.name}` with {len(data)} bytes.")


if __name__ == "__main__":
    LamplighterModel.main()
