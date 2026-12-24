"""Writes `mechanic.glb`, the character that the person plays, into `content/models/people/`.

The mechanic wears teal overalls over a yellow shirt, a yellow cap with goggles and a pack with the battery of the launcher, so the yellow of what the player uses reads from behind, where the camera follows. Run it from the repository with `uv run samples/games/bolt-city/tools/write-mechanic.py`. The same run always writes the same file.
"""

import math
from pathlib import Path

from haylen_art.figure_model import FigureModel
from haylen_art.mesh_shape import MeshShape


class MechanicModel(FigureModel):
    """Builds the mesh, the skeleton and the clips of the mechanic."""

    OUTPUT = Path(__file__).resolve().parents[1] / "content" / "models" / "people" / "mechanic.glb"

    # The colors in sRGB, from the palette of the style guide of the game.
    YELLOW = (1.0, 0.76, 0.22)
    YELLOW_DARK = (0.90, 0.58, 0.14)
    TEAL = (0.13, 0.55, 0.60)
    TEAL_DARK = (0.09, 0.40, 0.47)
    IRON = (0.25, 0.27, 0.40)
    SKY = (0.55, 0.85, 0.95)
    TROUSERS = TEAL
    HAIR = (0.30, 0.18, 0.15)
    # The columns of the mesh around the torso.
    COLUMNS = 64

    @staticmethod
    def torso_color(position: tuple, normal: tuple) -> tuple:
        """The overalls reach up to a bib in front and two straps, over the yellow shirt."""
        x, y, z = position
        if 0.488 < y < 0.522:
            return MechanicModel.IRON
        # The edges lie between two columns of the mesh, which turn by 5.6 degrees each, so they stay clean lines.
        turn = math.atan2(abs(x), abs(z) / 0.86) / (2 * math.pi) * MechanicModel.COLUMNS
        bib = z > 0.0 and y < 0.76 and turn < 6.5
        strap = 2.5 < turn < 6.5
        if y < 0.60 or bib or strap:
            return MechanicModel.TEAL
        return MechanicModel.YELLOW

    def build_torso(self) -> None:
        profile = [(0.39, 0.0), (0.385, 0.12), (0.395, 0.185), (0.43, 0.214), (0.47, 0.220), (0.486, 0.219), (0.489, 0.227), (0.521, 0.226), (0.524, 0.217)]
        profile += [(0.54 + 0.02 * step, 0.216 - 0.0016 * step) for step in range(11)]
        profile += [(0.76, 0.197), (0.785, 0.192), (0.81, 0.184), (0.84, 0.172), (0.87, 0.153), (0.895, 0.128), (0.915, 0.10), (0.93, 0.0)]
        self.revolve(profile, MechanicModel.torso_color, self.torso_bones, MechanicModel.COLUMNS, lambda point: (point[0], point[1], point[2] * 0.86))
        for side in (1.0, -1.0):
            self.ellipsoid((side * 0.080, 0.742, 0.158), (0.020, 0.020, 0.012), FigureModel.plain(MechanicModel.YELLOW), self.torso_bones, 6, 10)
        self.add(MeshShape.rounded_box((0.13, 0.09, 0.03), 0.012, 2), FigureModel.plain(MechanicModel.TEAL_DARK), (0.0, 0.645, 0.180), self.torso_bones)
        for x, tone in ((0.19, MechanicModel.YELLOW_DARK), (-0.19, MechanicModel.BOOT)):
            self.add(MeshShape.rounded_box((0.09, 0.13, 0.11), 0.025, 2), FigureModel.plain(tone), (x * 1.08, 0.455, 0.02), FigureModel.only("Hips"))

    def build_pack(self) -> None:
        """The pack on the back holds the battery, with a gauge that glows."""
        spine = FigureModel.only("Spine")
        self.add(MeshShape.rounded_box((0.26, 0.28, 0.13), 0.045, 3), FigureModel.plain(MechanicModel.YELLOW), (0.0, 0.725, -0.225), spine)
        self.add(MeshShape.rounded_box((0.28, 0.05, 0.15), 0.02, 2), FigureModel.plain(MechanicModel.IRON), (0.0, 0.64, -0.225), spine)
        self.add(MeshShape.rounded_box((0.05, 0.13, 0.02), 0.008, 2), FigureModel.plain(MechanicModel.SKY), (0.0, 0.76, -0.291), spine, part="glow")
        for side in (1.0, -1.0):
            self.limb((side * 0.085, 0.83, -0.20), (side * 0.085, 0.93, -0.20), (0.022, 0.018), FigureModel.plain(MechanicModel.IRON), spine, 12, 12)

    @staticmethod
    def visor(point: tuple) -> tuple:
        """Shapes the disc of the visor into a tongue in front of the cap, bent down at its sides."""
        x, y, z = point
        return (x, y - 1.1 * x * x - 0.10 * max(z, 0.0), 0.15 + z * 1.15 if z > 0.0 else 0.15 + z * 0.2)

    def build_head(self) -> None:
        self.build_face()
        head = FigureModel.only("Head")
        cap = [(1.195, 0.0), (1.20, 0.20), (1.205, 0.245), (1.215, 0.256), (1.235, 0.258), (1.245, 0.254), (1.29, 0.250), (1.335, 0.232), (1.375, 0.195), (1.405, 0.140), (1.42, 0.070), (1.424, 0.0)]
        self.revolve(cap, FigureModel.two_tone(MechanicModel.YELLOW, MechanicModel.YELLOW_DARK, -0.4), head, 40)
        self.revolve([(1.205, 0.0), (1.206, 0.18), (1.213, 0.205), (1.224, 0.205), (1.231, 0.18), (1.232, 0.0)], FigureModel.plain(MechanicModel.YELLOW_DARK), head, 36, MechanicModel.visor)
        self.ellipsoid((0.0, 1.426, 0.0), (0.028, 0.018, 0.028), FigureModel.plain(MechanicModel.YELLOW_DARK), head, 6, 10)
        band = [(1.262, 0.250), (1.262, 0.263), (1.297, 0.258), (1.297, 0.245), (1.262, 0.250)]
        self.surface(4, 40, lambda u, v: FigureModel.profile_point(band, u, v), FigureModel.plain(MechanicModel.IRON), head)
        for side in (1.0, -1.0):
            self.add(MeshShape.rounded_box((0.115, 0.082, 0.05), 0.028, 3), FigureModel.plain(MechanicModel.IRON), (side * 0.066, 1.295, 0.252), head)
            self.ellipsoid((side * 0.066, 1.296, 0.272), (0.042, 0.028, 0.012), FigureModel.plain(MechanicModel.SKY), head, 8, 14, "glass")

    @staticmethod
    def aim(share: float) -> tuple:
        """Holds the launcher in front of the chest with the right hand and steadies it with the left."""
        breath = math.sin(2 * math.pi * share)
        turns = MechanicModel.reach(1.32, 0.02 + 0.01 * breath, 0.28)
        turns["UpperArmL"] = FigureModel.turn((FigureModel.Y, -1.55), (FigureModel.Z, -0.06))
        turns["ForearmL"] = FigureModel.turn((FigureModel.Y, -0.55))
        turns["Spine"] = FigureModel.turn((FigureModel.Y, 0.18), (FigureModel.X, 0.02))
        turns["Head"] = FigureModel.turn((FigureModel.Y, -0.18), (FigureModel.X, 0.04))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def fire(share: float) -> tuple:
        """The launcher kicks back and settles into the aim."""
        kick = FigureModel.keys(((0.0, 0.0), (0.18, 1.0), (1.0, 0.0)), share)
        turns, moved = MechanicModel.aim(0.0)
        for bone, angle in (("UpperArmL", -0.22), ("UpperArmR", -0.22), ("Spine", -0.10)):
            turns[bone] = FigureModel.multiply(FigureModel.turn((FigureModel.X, angle * kick)), turns[bone])
        return turns, moved

    @staticmethod
    def repair(share: float) -> tuple:
        """The person leans over a panel and turns a wrench with the right hand."""
        work = math.sin(2 * math.pi * share)
        turns = MechanicModel.reach(1.05, 0.35, 0.50)
        turns["UpperArmR"] = FigureModel.turn((FigureModel.Y, 1.05), (FigureModel.Z, 0.35 + 0.22 * work))
        turns["ForearmR"] = FigureModel.turn((FigureModel.X, 0.5 * work), (FigureModel.Y, 0.50))
        turns["Spine"] = FigureModel.turn((FigureModel.X, 0.20 + 0.03 * work))
        turns["Head"] = FigureModel.turn((FigureModel.X, 0.10))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def stagger(share: float) -> tuple:
        """A hit throws the chest back, and the person catches the balance again."""
        hit = FigureModel.keys(((0.0, 0.0), (0.22, 1.0), (1.0, 0.0)), share)
        turns = MechanicModel.arms(1.15 - 0.55 * hit, 0.05 - 0.4 * hit, 0.05 - 0.4 * hit)
        turns |= MechanicModel.legs(0.30 * hit, -0.25 * hit, 0.25 * hit, 0.35 * hit)
        turns["Spine"] = FigureModel.turn((FigureModel.X, -0.40 * hit))
        turns["Head"] = FigureModel.turn((FigureModel.X, 0.25 * hit))
        return turns, (0.0, -0.03 * hit, 0.0)

    @staticmethod
    def cheer(share: float) -> tuple:
        phase = 2 * math.pi * share
        hop = abs(math.sin(phase))
        turns = MechanicModel.arms(-0.85 + 0.2 * math.sin(2 * phase), 0.1, 0.1, 0.2)
        turns |= MechanicModel.legs(0.35 * hop, 0.35 * hop, 0.7 * hop, 0.7 * hop)
        turns["Head"] = FigureModel.turn((FigureModel.X, -0.18))
        return turns, (0.0, 0.10 * hop, 0.0)

    @staticmethod
    def main() -> None:
        model = MechanicModel()
        model.build_torso()
        model.build_pack()
        model.build_head()
        model.build_limbs()
        clips = [("idle", 3.0, True, model.idle), ("walk", 0.9, True, model.walk), ("run", 0.6, True, model.run), ("leap", 0.8, True, model.leap), ("swim", 1.2, True, model.swim)]
        clips += [("sit", 3.0, True, model.sit), ("aim", 2.0, True, model.aim), ("fire", 0.3, False, model.fire), ("repair", 0.8, True, model.repair)]
        clips += [("stagger", 0.5, False, model.stagger), ("cheer", 0.8, True, model.cheer)]
        data = model.rigged_glb("Mechanic", clips)
        MechanicModel.OUTPUT.write_bytes(data)
        print(f"Wrote `{MechanicModel.OUTPUT.name}` with {len(data)} bytes.")


if __name__ == "__main__":
    MechanicModel.main()
