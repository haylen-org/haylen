"""Writes the service robots of the city, one file for each, into `content/models/robots/`: the sweeper, the courier and the lifter.

The storm charged them, so each one carries the red of what goes against the player and an eye that glows. The eye has a material of its own, `eye`, whose color the game changes with the mood of the robot. Run it from the repository with `uv run samples/games/bolt-city/tools/write-robots.py`. The same run always writes the same files.
"""

import math
from pathlib import Path
from typing import ClassVar

from haylen_art.mesh_shape import MeshShape
from haylen_art.rig_model import RigModel


class RobotModel(RigModel):
    """Builds a robot of rigid parts, each of which follows one bone. A robot stands on `y` 0 and faces along `z`."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models" / "robots"

    # The colors in sRGB, from the palette of the style guide of the game.
    SHELL = (0.93, 0.93, 0.97)
    SHELL_DARK = (0.68, 0.70, 0.80)
    RED = (0.94, 0.28, 0.24)
    IRON = (0.25, 0.27, 0.40)
    RUBBER = (0.16, 0.16, 0.24)
    STEEL = (0.62, 0.65, 0.74)
    EYE = (1.0, 0.36, 0.28)
    BRISTLE = (0.45, 0.78, 0.86)

    # The bones of each robot, its name, its parent and its place at rest.
    SKELETONS: ClassVar[dict[str, tuple]] = {
        "sweeper": (("Body", None, (0.0, 0.20, 0.0)), ("Head", "Body", (0.0, 0.42, 0.0)), ("BrushL", "Body", (0.36, 0.08, 0.30)), ("BrushR", "Body", (-0.36, 0.08, 0.30))),
        "courier": (
            ("Body", None, (0.0, 0.62, 0.0)),
            ("Head", "Body", (0.0, 1.02, 0.02)),
            ("ArmL", "Body", (0.33, 0.84, 0.0)),
            ("ArmR", "Body", (-0.33, 0.84, 0.0)),
            ("WheelL", "Body", (0.25, 0.24, 0.0)),
            ("WheelR", "Body", (-0.25, 0.24, 0.0)),
        ),
        "lifter": (
            ("Body", None, (0.0, 0.55, 0.0)),
            ("Torso", "Body", (0.0, 0.85, 0.0)),
            ("Head", "Torso", (0.0, 1.78, 0.18)),
            ("UpperArmL", "Torso", (0.72, 1.55, 0.05)),
            ("ForearmL", "UpperArmL", (0.80, 1.05, 0.10)),
            ("UpperArmR", "Torso", (-0.72, 1.55, 0.05)),
            ("ForearmR", "UpperArmR", (-0.80, 1.05, 0.10)),
        ),
    }

    def __init__(self, kind: str) -> None:
        super().__init__(RobotModel.SKELETONS[kind])
        self.kind = kind

    def block(self, bone: str, size: tuple, place: tuple, color: tuple, radius: float = 0.03, part: str = "paint") -> None:
        """Adds a rounded box of one color that follows a bone."""
        self.add(MeshShape.soft_box(size, radius), RigModel.plain(color), place, RigModel.only(bone), part)

    def wheel(self, bone: str, radius: float, width: float) -> None:
        """Adds a tire with a hub around the place of its bone, whose axle runs along `x`."""
        x, y, z = self.rest(bone)
        profile = [(-0.5, 0.0), (-0.5, 0.62), (-0.44, 0.94), (0.0, 1.0), (0.44, 0.94), (0.5, 0.62), (0.5, 0.0)]
        turned = [(height * width, reach * radius) for height, reach in profile]
        self.revolve(turned, RobotModel.tire_color((y, z), radius * 0.64), RigModel.only(bone), 14, lambda point: (x + point[1], y + point[0], z + point[2]))
        for step in range(4):
            angle = math.pi / 2 * step
            for side in (-0.5, 0.5):
                self.ellipsoid(
                    (x + side * width, y + radius * 0.34 * math.sin(angle), z + radius * 0.34 * math.cos(angle)), (0.014, 0.022, 0.022), RigModel.plain(RobotModel.IRON), RigModel.only(bone), 4, 6
                )

    @staticmethod
    def tire_color(axle: tuple, hub: float):
        """Returns the paint of a wheel around the height and the depth of its axle, steel up to the radius of the hub and rubber around it."""
        return lambda position, normal: RobotModel.RUBBER if math.hypot(position[1] - axle[0], position[2] - axle[1]) > hub else RobotModel.STEEL

    def eye(self, bone: str, place: tuple, radii: tuple) -> None:
        """Adds a dark visor with the glowing eye in it."""
        x, y, z = place
        self.ellipsoid(place, radii, RigModel.plain(RobotModel.IRON), RigModel.only(bone), 5, 12, "gloss")
        self.ellipsoid((x, y, z + radii[2] * 0.72), (radii[0] * 0.42, radii[1] * 0.55, radii[2] * 0.45), RigModel.plain(RobotModel.EYE), RigModel.only(bone), 4, 10, "eye")

    def antenna(self, bone: str, foot: tuple, height: float) -> None:
        x, y, z = foot
        self.limb(foot, (x, y + height, z), (0.014, 0.010), RigModel.plain(RobotModel.IRON), RigModel.only(bone), 4, 5)
        self.ellipsoid((x, y + height + 0.03, z), (0.035, 0.035, 0.035), RigModel.plain(RobotModel.RED), RigModel.only(bone), 5, 8)

    @staticmethod
    def shell_color(low: float, high: float):
        """Returns the paint of a light shell with a red stripe between two heights and a darker side below."""
        return lambda position, normal: RobotModel.RED if low < position[1] < high else (RobotModel.SHELL if position[1] >= high else RobotModel.SHELL_DARK)

    def build_sweeper(self) -> None:
        """A flat round robot that sweeps the streets with two brushes, 0.9 meters wide."""
        body, head = RigModel.only("Body"), RigModel.only("Head")
        shell = [(0.07, 0.0), (0.07, 0.34), (0.10, 0.40), (0.175, 0.435), (0.179, 0.437), (0.235, 0.442), (0.239, 0.440), (0.30, 0.42), (0.36, 0.36), (0.395, 0.26), (0.405, 0.0)]
        self.revolve(shell, RobotModel.shell_color(0.177, 0.237), body, 18, crisp=True)
        self.revolve([(0.39, 0.0), (0.39, 0.20), (0.41, 0.215), (0.45, 0.205), (0.50, 0.16), (0.53, 0.09), (0.54, 0.0)], RigModel.plain(RobotModel.SHELL), head, 12)
        self.eye("Head", (0.0, 0.455, 0.15), (0.12, 0.062, 0.075))
        self.antenna("Head", (-0.09, 0.51, -0.07), 0.16)
        for side in (1.0, -1.0):
            self.ellipsoid((side * 0.32, 0.07, -0.12), (0.05, 0.07, 0.09), RigModel.plain(RobotModel.RUBBER), body, 5, 8)
        for bone in ("BrushL", "BrushR"):
            x, _, z = self.rest(bone)
            self.revolve(
                [(0.075, 0.0), (0.075, 0.08), (0.10, 0.085), (0.115, 0.05), (0.12, 0.0)],
                RigModel.plain(RobotModel.RED),
                RigModel.only(bone),
                8,
                lambda point, x=x, z=z: (point[0] + x, point[1], point[2] + z),
            )
            for step in range(8):
                angle = 2 * math.pi * step / 8
                tip = (x + 0.19 * math.sin(angle), 0.014, z + 0.19 * math.cos(angle))
                self.limb((x + 0.06 * math.sin(angle), 0.075, z + 0.06 * math.cos(angle)), tip, (0.016, 0.012), RigModel.plain(RobotModel.BRISTLE), RigModel.only(bone), 4, 4)

    def build_courier(self) -> None:
        """A robot on two wheels with a box for parcels on its back, 1.3 meters tall and fast."""
        self.block("Body", (0.44, 0.50, 0.34), (0.0, 0.66, 0.0), RobotModel.SHELL, 0.09)
        self.block("Body", (0.455, 0.07, 0.355), (0.0, 0.55, 0.0), RobotModel.RED, 0.03)
        self.block("Body", (0.30, 0.16, 0.22), (0.0, 0.37, 0.0), RobotModel.IRON, 0.05)
        self.limb((-0.19, 0.24, 0.0), (0.19, 0.24, 0.0), (0.045, 0.045), RigModel.plain(RobotModel.IRON), RigModel.only("Body"), 4, 7)
        self.limb((0.0, 0.36, 0.0), (0.0, 0.25, 0.0), (0.06, 0.05), RigModel.plain(RobotModel.IRON), RigModel.only("Body"), 4, 7)
        self.block("Body", (0.46, 0.44, 0.30), (0.0, 0.74, -0.33), RobotModel.RED, 0.04)
        self.block("Body", (0.48, 0.05, 0.32), (0.0, 0.94, -0.33), RobotModel.SHELL, 0.02)
        self.block("Body", (0.16, 0.12, 0.02), (0.0, 0.74, -0.482), RobotModel.SHELL, 0.008)
        for step, (x, y) in enumerate(((0.10, 0.72), (0.0, 0.72), (-0.10, 0.72))):
            self.ellipsoid((x, y, 0.172), (0.024, 0.024, 0.012), RigModel.plain(RobotModel.STEEL if step else RobotModel.RED), RigModel.only("Body"), 4, 7)
        self.limb((0.0, 0.88, 0.0), (0.0, 0.98, 0.0), (0.07, 0.06), RigModel.plain(RobotModel.IRON), RigModel.only("Body"), 5, 8)
        self.block("Head", (0.42, 0.27, 0.32), (0.0, 1.12, 0.02), RobotModel.SHELL, 0.11)
        self.eye("Head", (0.0, 1.12, 0.165), (0.165, 0.085, 0.055))
        self.antenna("Head", (0.12, 1.24, -0.04), 0.14)
        for bone, side in (("ArmL", 1.0), ("ArmR", -1.0)):
            x, y, z = self.rest(bone)
            only = RigModel.only(bone)
            self.ellipsoid((x - side * 0.05, y, z), (0.075, 0.075, 0.075), RigModel.plain(RobotModel.RED), only, 5, 8)
            self.limb((x, y, z), (x + side * 0.02, y - 0.28, z + 0.05), (0.036, 0.034), RigModel.plain(RobotModel.STEEL), only, 4, 7)
            for finger in (-1.0, 1.0):
                self.limb((x + side * 0.02, y - 0.29, z + 0.05), (x + side * 0.02, y - 0.39, z + 0.06 + finger * 0.05), (0.030, 0.020), RigModel.plain(RobotModel.IRON), only, 4, 5)
        for bone in ("WheelL", "WheelR"):
            self.wheel(bone, 0.24, 0.10)

    def tread(self, side: float) -> None:
        """Adds a track of rubber around its wheels, a long loop with ribs."""
        only = RigModel.only("Body")
        self.surface(5, 14, lambda u, v: RobotModel.track_point(side * 0.50, u, v), RigModel.plain(RobotModel.RUBBER), only)
        self.block("Body", (0.36, 0.20, 0.86), (side * 0.50, 0.27, 0.0), RobotModel.IRON, 0.09)
        for step in range(5):
            place = -0.40 + 0.20 * step
            for height in (0.012, 0.508):
                self.add(MeshShape.box((0.36, 0.03, 0.09)), RigModel.plain(RobotModel.IRON), (side * 0.50, height, place), only)
        for step in range(3):
            self.ellipsoid((side * 0.68, 0.27, -0.30 + 0.30 * step), (0.03, 0.075, 0.075), RigModel.plain(RobotModel.STEEL), only, 4, 9)

    @staticmethod
    def track_point(x: float, u: float, v: float) -> tuple:
        """Returns a point of a track around its wheels, a flat loop that is round at both ends, whose sides close it."""
        ring = round(u * 5)
        side, share = divmod(round(v * 14) % 14, 7)
        turn = math.pi * share / 6 + math.pi * side
        size = 0.0 if ring in (0, 5) else 1.0
        y, z = 0.25 * math.cos(turn), 0.25 * math.sin(turn) + (0.37 if side == 0 else -0.37)
        return (x + (-0.17 if ring < 3 else 0.17), 0.26 + y * size, z * size)

    def build_lifter(self) -> None:
        """A heavy robot on tracks with two arms that lift crates, 2.1 meters tall."""
        self.tread(1.0)
        self.tread(-1.0)
        self.block("Body", (0.72, 0.30, 0.90), (0.0, 0.48, 0.0), RobotModel.IRON, 0.07)
        self.limb((0.0, 0.60, 0.0), (0.0, 0.88, 0.0), (0.24, 0.22), RigModel.plain(RobotModel.STEEL), RigModel.only("Body"), 6, 12)
        self.block("Torso", (1.16, 0.86, 0.78), (0.0, 1.32, 0.0), RobotModel.SHELL, 0.16)
        self.block("Torso", (1.18, 0.12, 0.80), (0.0, 1.06, 0.0), RobotModel.RED, 0.05)
        self.block("Torso", (0.52, 0.34, 0.06), (0.0, 1.38, 0.385), RobotModel.SHELL_DARK, 0.025)
        for step in range(3):
            self.block("Torso", (0.40, 0.035, 0.03), (0.0, 1.30 + 0.08 * step, 0.418), RobotModel.IRON, 0.012)
        for side in (1.0, -1.0):
            self.limb((side * 0.26, 1.60, -0.36), (side * 0.26, 1.98, -0.42), (0.065, 0.055), RigModel.plain(RobotModel.IRON), RigModel.only("Torso"), 6, 8)
        self.block("Head", (0.56, 0.34, 0.46), (0.0, 1.90, 0.16), RobotModel.SHELL, 0.13)
        self.eye("Head", (0.0, 1.90, 0.36), (0.22, 0.10, 0.07))
        self.block("Head", (0.60, 0.06, 0.14), (0.0, 2.045, 0.26), RobotModel.RED, 0.025)
        for suffix in ("L", "R"):
            upper, lower = RigModel.only("UpperArm" + suffix), "Forearm" + suffix
            shoulder, elbow = self.rest("UpperArm" + suffix), self.rest(lower)
            self.ellipsoid(shoulder, (0.19, 0.20, 0.20), RigModel.plain(RobotModel.RED), upper, 6, 10)
            self.limb(shoulder, elbow, (0.10, 0.09), RigModel.plain(RobotModel.STEEL), upper, 4, 9)
            self.ellipsoid(elbow, (0.145, 0.145, 0.145), RigModel.plain(RobotModel.IRON), RigModel.only(lower), 5, 9)
            hand = (elbow[0], elbow[1] - 0.42, elbow[2] + 0.12)
            self.limb(elbow, hand, (0.11, 0.14), RigModel.plain(RobotModel.SHELL), RigModel.only(lower), 5, 10)
            for finger in (-1.0, 1.0):
                self.block(lower, (0.20, 0.22, 0.06), (hand[0], hand[1] - 0.20, hand[2] + finger * 0.11), RobotModel.IRON, 0.025)

    @staticmethod
    def sway(share: float, count: float = 1.0) -> float:
        return math.sin(2 * math.pi * count * share)

    def sweeper_pose(self, clip: str, share: float) -> tuple:
        spin = 2 * math.pi * share
        x, y, z = RigModel.X, RigModel.Y, RigModel.Z
        turns = {"BrushL": RigModel.turn((y, spin)), "BrushR": RigModel.turn((y, -spin))}
        if clip == "idle":
            return {"Head": RigModel.turn((y, 0.5 * RobotModel.sway(share)))}, (0.0, 0.0, 0.0)
        if clip == "move":
            turns["Body"] = RigModel.turn((z, 0.02 * RobotModel.sway(share, 2)))
            return turns, (0.0, 0.006 * abs(RobotModel.sway(share, 2)), 0.0)
        if clip == "attack":
            rush = RigModel.keys(((0.0, 0.0), (0.35, -1.0), (0.6, 1.0), (1.0, 0.0)), share)
            turns["Body"] = RigModel.turn((x, 0.22 * rush))
            return turns, (0.0, 0.05 * abs(rush), 0.16 * rush)
        hit = RigModel.keys(((0.0, 0.0), (0.25, 1.0), (1.0, 0.0)), share)
        return {"Body": RigModel.turn((x, -0.30 * hit)), "Head": RigModel.turn((z, 0.35 * hit * RobotModel.sway(share, 3)))}, (0.0, 0.05 * hit, 0.0)

    def courier_pose(self, clip: str, share: float) -> tuple:
        x, y, z = RigModel.X, RigModel.Y, RigModel.Z
        if clip == "idle":
            lean = 0.05 * RobotModel.sway(share)
            wheels = RigModel.turn((x, 0.35 * RobotModel.sway(share)))
            return {"Body": RigModel.turn((x, lean)), "Head": RigModel.turn((y, 0.45 * RobotModel.sway(share)), (x, -lean)), "WheelL": wheels, "WheelR": wheels}, (0.0, 0.0, 0.0)
        if clip == "move":
            wheels = RigModel.turn((x, 2 * math.pi * share))
            swing = 0.12 * RobotModel.sway(share)
            arms = RigModel.turn((x, 0.75 + swing))
            return {"Body": RigModel.turn((x, 0.20)), "Head": RigModel.turn((x, -0.18)), "ArmL": arms, "ArmR": RigModel.turn((x, 0.75 - swing)), "WheelL": wheels, "WheelR": wheels}, (
                0.0,
                0.01 * abs(RobotModel.sway(share)),
                0.0,
            )
        if clip == "attack":
            punch = RigModel.keys(((0.0, 0.0), (0.35, -0.5), (0.55, 1.0), (1.0, 0.0)), share)
            arms = RigModel.turn((x, -1.55 * punch))
            return {"Body": RigModel.turn((x, 0.30 * punch)), "ArmL": arms, "ArmR": arms}, (0.0, 0.0, 0.10 * punch)
        hit = RigModel.keys(((0.0, 0.0), (0.25, 1.0), (1.0, 0.0)), share)
        return {
            "Body": RigModel.turn((x, -0.35 * hit)),
            "Head": RigModel.turn((z, 0.4 * hit * RobotModel.sway(share, 3))),
            "ArmL": RigModel.turn((z, 0.7 * hit)),
            "ArmR": RigModel.turn((z, -0.7 * hit)),
        }, (0.0, 0.0, -0.05 * hit)

    def lifter_pose(self, clip: str, share: float) -> tuple:
        x, y, z = RigModel.X, RigModel.Y, RigModel.Z
        sway = RobotModel.sway(share)
        if clip == "idle":
            arm = RigModel.turn((x, 0.05 * sway))
            return {"Torso": RigModel.turn((y, 0.16 * sway)), "Head": RigModel.turn((y, 0.30 * RobotModel.sway(share + 0.1))), "UpperArmL": arm, "UpperArmR": arm}, (0.0, 0.0, 0.0)
        if clip == "move":
            turns = {"Torso": RigModel.turn((x, 0.06), (z, 0.03 * sway)), "Head": RigModel.turn((x, -0.05))}
            turns |= {
                "UpperArmL": RigModel.turn((x, -0.25 + 0.08 * sway)),
                "UpperArmR": RigModel.turn((x, -0.25 - 0.08 * sway)),
                "ForearmL": RigModel.turn((x, -0.6)),
                "ForearmR": RigModel.turn((x, -0.6)),
            }
            return turns, (0.0, 0.012 * abs(RobotModel.sway(share, 2)), 0.0)
        if clip == "attack":
            lift = RigModel.keys(((0.0, 0.0), (0.45, 1.0), (0.62, 0.15), (1.0, 0.0)), share)
            slam = RigModel.keys(((0.0, 0.0), (0.45, 0.0), (0.62, 1.0), (0.8, 0.9), (1.0, 0.0)), share)
            arm, fore = RigModel.turn((x, -2.5 * lift - 0.9 * slam)), RigModel.turn((x, -0.5 * lift - 0.2 * slam))
            return {"Torso": RigModel.turn((x, -0.18 * lift + 0.38 * slam)), "UpperArmL": arm, "UpperArmR": arm, "ForearmL": fore, "ForearmR": fore}, (0.0, 0.0, 0.0)
        hit = RigModel.keys(((0.0, 0.0), (0.25, 1.0), (1.0, 0.0)), share)
        return {"Torso": RigModel.turn((x, -0.16 * hit), (y, 0.10 * hit)), "Head": RigModel.turn((x, -0.2 * hit))}, (0.0, 0.0, -0.04 * hit)

    @staticmethod
    def write(kind: str, lengths: tuple) -> None:
        """Writes a robot with its clips, whose lengths in seconds stand in the order `idle`, `move`, `attack` and `hit`.

        The blow of `attack` lands at the `windUp` of the robot in `source/config.lua`, so its length is that time over the share of the clip where the pose strikes.
        """
        model = RobotModel(kind)
        getattr(model, "build_" + kind)()
        pose = getattr(model, kind + "_pose")
        clips = [(clip, length, clip in ("idle", "move"), lambda share, clip=clip: pose(clip, share)) for clip, length in zip(("idle", "move", "attack", "hit"), lengths, strict=True)]
        data = model.rigged_glb(kind.capitalize(), clips)
        (RobotModel.FOLDER / f"{kind}.glb").write_bytes(data)
        print(f"Wrote `{kind}.glb` with {len(data)} bytes.")

    @staticmethod
    def main() -> None:
        RobotModel.write("sweeper", (3.0, 0.5, 1.0 / 0.6, 0.4))
        RobotModel.write("courier", (2.4, 0.4, 0.7 / 0.55, 0.4))
        RobotModel.write("lifter", (4.0, 1.0, 1.6 / 0.62, 0.4))


if __name__ == "__main__":
    RobotModel.main()
