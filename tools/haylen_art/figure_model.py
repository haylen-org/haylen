import math

from haylen_art.rig_model import RigModel


class FigureModel(RigModel):
    """Builds the people of the samples in the proportions of the family of Tiny Island: the skeleton of fifteen bones, the arms, the legs and the boots with their joints, and the clips that every person moves with. A person stands on `y` 0 and faces along `z`, and a class of a sample adds the clothes, the head and the clips of its own and names the colors."""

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

    # The profile of the cuff of a boot, pairs of a height and a radius.
    BOOT_CUFF = ((0.07, 0.0), (0.07, 0.074), (0.15, 0.078), (0.165, 0.084), (0.175, 0.092), (0.205, 0.092), (0.215, 0.084), (0.215, 0.0))

    # The colors in sRGB that a class of a person replaces with those of its clothes.
    SLEEVE = (1.0, 0.76, 0.22)
    CUFF = (0.99, 0.92, 0.77)
    TROUSERS = (0.22, 0.25, 0.42)
    BOOT = (0.48, 0.29, 0.19)
    SOLE = (0.25, 0.16, 0.13)
    SKIN = (0.98, 0.78, 0.60)
    CHEEK = (0.98, 0.58, 0.50)
    HAIR = (0.55, 0.28, 0.16)
    INK = (0.12, 0.11, 0.20)
    GLINT = (0.99, 0.92, 0.77)

    def __init__(self) -> None:
        super().__init__(FigureModel.BONES)

    @staticmethod
    def torso_bones(position: tuple) -> list:
        """Returns the bones of the clothes of the torso, which bend at the waist."""
        spine = RigModel.smooth(0.52, 0.74, position[1])
        return [("Hips", 1.0 - spine), ("Spine", spine)]

    def face_color(self, position: tuple, normal: tuple) -> tuple:
        """The face is warm skin with a cheek on each side, in front of short hair."""
        if position[2] < -0.02 and position[1] < 1.2:
            return self.HAIR
        cheek = min(math.dist(position, (side * 0.135, 1.06, 0.185)) for side in (1.0, -1.0))
        return RigModel.blend(self.CHEEK, self.SKIN, RigModel.smooth(0.03, 0.10, cheek))

    def build_face(self) -> None:
        """Adds the head with its eyes and its nose, which a hat or hair covers from above."""
        head = RigModel.only("Head")
        self.ellipsoid((0.0, 1.13, 0.0), (0.245, 0.225, 0.23), self.face_color, head, 10, 16)
        for side in (1.0, -1.0):
            self.ellipsoid((side * 0.088, 1.118, 0.207), (0.032, 0.044, 0.026), RigModel.plain(self.INK), head, 4, 8)
            self.ellipsoid((side * 0.080, 1.135, 0.231), (0.010, 0.012, 0.007), RigModel.plain(self.GLINT), head, 2, 4)
        self.ellipsoid((0.0, 1.072, 0.228), (0.026, 0.022, 0.022), RigModel.plain(self.CHEEK), head, 4, 6)

    def build_limbs(self) -> None:
        """Adds both arms and both legs."""
        for side, suffix in ((1.0, "L"), (-1.0, "R")):
            self.build_arm(side, suffix)
            self.build_leg(side, suffix)

    def arm_bones(self, side: str):
        upper, lower = "UpperArm" + side, "Forearm" + side
        elbow = abs(self.rest(lower)[0])
        return lambda position: FigureModel.joint(upper, lower, RigModel.smooth(elbow - 0.05, elbow + 0.05, abs(position[0])))

    @staticmethod
    def joint(upper: str, lower: str, share: float) -> list:
        return [(upper, 1.0 - share), (lower, share)]

    def build_arm(self, side: float, suffix: str) -> None:
        height = 0.80
        bones = self.arm_bones(suffix)
        self.limb((side * 0.13, height, 0.0), (side * 0.43, height, 0.0), (0.075, 0.066), RigModel.plain(self.SLEEVE), bones, 8, 8)
        self.limb((side * 0.425, height, 0.0), (side * 0.455, height, 0.0), (0.072, 0.072), RigModel.plain(self.CUFF), bones, 6, 8)
        self.ellipsoid((side * 0.535, height, 0.0), (0.075, 0.068, 0.072), RigModel.plain(self.SKIN), RigModel.only("Hand" + suffix), 5, 7)

    def leg_bones(self, side: str):
        return lambda position: FigureModel.joint("Thigh" + side, "Shin" + side, 1.0 - RigModel.smooth(0.25, 0.33, position[1]))

    def build_leg(self, side: float, suffix: str) -> None:
        x = side * 0.11
        self.limb((x, 0.47, 0.0), (x, 0.16, 0.0), (0.088, 0.070), RigModel.plain(self.TROUSERS), self.leg_bones(suffix), 8, 8)
        shin = RigModel.only("Shin" + suffix)
        self.revolve(FigureModel.BOOT_CUFF, self.boot_color, shin, 8, lambda point: (point[0] + x, point[1], point[2]))
        self.surface(6, 9, lambda u, v: FigureModel.boot_point(x, u, v), self.boot_color, RigModel.only("Foot" + suffix))

    @staticmethod
    def boot_point(x: float, u: float, v: float) -> tuple:
        """Returns a point of a boot: an egg longer toward the toes and flat under its sole."""
        px, py, pz = RigModel.ellipsoid_point((x, 0.055, 0.03), (0.088, 0.10, 0.145), u, v)
        return (px, max(py, 0.0), pz)

    def boot_color(self, position: tuple, normal: tuple) -> tuple:
        return self.SOLE if position[1] < 0.028 else self.BOOT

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
        turns = FigureModel.arms(1.15 + 0.03 * breath, 0.05, 0.05)
        turns["Spine"] = RigModel.turn((RigModel.X, 0.03 * breath))
        turns["Head"] = RigModel.turn((RigModel.Y, 0.16 * math.sin(2 * math.pi * share + 0.6)), (RigModel.X, -0.02 * breath))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def run(share: float) -> tuple:
        phase = 2 * math.pi * share
        stride = math.sin(phase)
        turns = FigureModel.arms(1.05, -0.75 * stride, 0.75 * stride, 0.95)
        turns |= FigureModel.legs(0.80 * stride + 0.12, -0.80 * stride + 0.12, 0.25 + 0.75 * max(math.cos(phase), 0.0), 0.25 + 0.75 * max(-math.cos(phase), 0.0))
        turns["Hips"] = RigModel.turn((RigModel.X, 0.10), (RigModel.Y, 0.14 * stride))
        turns["Spine"] = RigModel.turn((RigModel.X, 0.08), (RigModel.Y, -0.26 * stride))
        turns["Head"] = RigModel.turn((RigModel.X, -0.14), (RigModel.Y, 0.12 * stride))
        return turns, (0.0, 0.035 * abs(math.cos(phase)) - 0.03, 0.0)

    @staticmethod
    def walk(share: float) -> tuple:
        phase = 2 * math.pi * share
        stride = math.sin(phase)
        turns = FigureModel.arms(1.12, -0.40 * stride, 0.40 * stride, 0.35)
        turns |= FigureModel.legs(0.48 * stride + 0.04, -0.48 * stride + 0.04, 0.10 + 0.55 * max(math.cos(phase), 0.0), 0.10 + 0.55 * max(-math.cos(phase), 0.0))
        turns["Hips"] = RigModel.turn((RigModel.Y, 0.08 * stride))
        turns["Spine"] = RigModel.turn((RigModel.X, 0.03), (RigModel.Y, -0.15 * stride))
        turns["Head"] = RigModel.turn((RigModel.X, -0.03), (RigModel.Y, 0.07 * stride))
        return turns, (0.0, 0.015 * abs(math.cos(phase)) - 0.015, 0.0)

    @staticmethod
    def leap(share: float) -> tuple:
        sway = math.sin(2 * math.pi * share)
        turns = FigureModel.arms(0.35 + 0.08 * sway, 0.3, 0.3, 0.3)
        turns |= FigureModel.legs(0.75, 0.05, 1.05, 0.55)
        turns["Spine"] = RigModel.turn((RigModel.X, 0.10))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def swim(share: float) -> tuple:
        phase = 2 * math.pi * share
        stroke = math.sin(phase)
        turns = FigureModel.reach(0.85 + 0.55 * math.cos(phase), 0.15 + 0.15 * stroke, 0.30)
        turns |= FigureModel.legs(0.35 * stroke, -0.35 * stroke, 0.45, 0.45)
        turns["Hips"] = RigModel.turn((RigModel.X, 0.45))
        turns["Head"] = RigModel.turn((RigModel.X, -0.40))
        return turns, (0.0, 0.03 * stroke, 0.0)

    @staticmethod
    def sit(share: float) -> tuple:
        breath = math.sin(2 * math.pi * share)
        turns = FigureModel.arms(0.95, 0.65, 0.65, 0.55)
        turns |= FigureModel.legs(1.35, 1.35, 1.25, 1.25)
        turns["Spine"] = RigModel.turn((RigModel.X, 0.04 + 0.03 * breath))
        return turns, (0.0, -0.20, 0.0)
