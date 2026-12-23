"""Writes `lamplighter.glb`, the character that the person plays, into `content/models/`.

The lamplighter is made for the game in the proportions of the family of Tiny Island: a head and a hat of about 40 percent of the height, small round hands and short legs. A yellow coat with a cream hem and a hat with a wide brim read from far away over the green and the blue of the island, by day and by night. One painted mesh bends with fifteen bones, whose thighs, shins and feet let the engine stand each foot on the ground. Run it from the repository with `uv run samples/games/lantern-cove/tools/write-lamplighter.py`. The same run always writes the same file.
"""

import math
from pathlib import Path

from haylen_art.figure_model import FigureModel


class LamplighterModel(FigureModel):
    """Builds the mesh, the skeleton and the clips of the lamplighter, who stands on `y` 0 and faces along `z`."""

    OUTPUT = Path(__file__).resolve().parents[1] / "content" / "models" / "lamplighter.glb"

    # The colors of the parts in sRGB, from the palette of the style guide of the game.
    COAT = (1.0, 0.76, 0.22)
    COAT_DARK = (0.90, 0.58, 0.14)
    CREAM = (0.99, 0.92, 0.77)
    NAVY = (0.22, 0.25, 0.42)

    @staticmethod
    def coat_color(position: tuple, normal: tuple) -> tuple:
        """The coat is yellow over a cream hem, with a darker seam where it closes in front."""
        if position[1] < 0.42:
            return LamplighterModel.CREAM
        if position[1] < 0.80 and normal[2] > 0.3 and abs(position[0]) < 0.02:
            return LamplighterModel.COAT_DARK
        return LamplighterModel.COAT

    def build_coat(self) -> None:
        profile = [(0.45, 0.0), (0.43, 0.14), (0.37, 0.235), (0.365, 0.25), (0.375, 0.262), (0.415, 0.257), (0.422, 0.255), (0.50, 0.232), (0.58, 0.212)]
        profile += [(0.66, 0.204), (0.74, 0.200), (0.81, 0.186), (0.87, 0.155), (0.91, 0.115), (0.93, 0.0)]
        self.revolve(profile, LamplighterModel.coat_color, self.torso_bones, 32, lambda point: (point[0], point[1], point[2] * 0.86))
        for height in (0.52, 0.63, 0.74):
            self.ellipsoid((0.06, height, 0.172 + (0.63 - height) * 0.11), (0.022, 0.022, 0.014), FigureModel.plain(LamplighterModel.INK), self.torso_bones, 6, 10)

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
        self.build_face()
        hat = [(1.21, 0.0), (1.215, 0.20), (1.205, 0.30), (1.195, 0.37), (1.202, 0.39), (1.217, 0.385), (1.232, 0.32), (1.245, 0.268), (1.255, 0.262)]
        hat += [(1.275, 0.261), (1.283, 0.260), (1.34, 0.248), (1.40, 0.215), (1.45, 0.155), (1.475, 0.08), (1.48, 0.0)]
        self.revolve(hat, LamplighterModel.hat_color, FigureModel.only("Head"), 36, LamplighterModel.brim)

    @staticmethod
    def hat_color(position: tuple, normal: tuple) -> tuple:
        """The hat is yellow with a navy band over its brim and a darker lining under it."""
        height, reach = position[1] + position[2] * 0.10, math.hypot(position[0], position[2])
        if normal[1] < -0.4 and reach < 0.40 and height < 1.235:
            return LamplighterModel.COAT_DARK
        return LamplighterModel.NAVY if 1.244 < height < 1.279 and reach < 0.28 else LamplighterModel.COAT

    @staticmethod
    def carry(share: float) -> tuple:
        """Both arms reach forward around a barrel that the person holds before the chest."""
        turns = LamplighterModel.reach(0.95, 0.30, 0.55)
        turns["Spine"] = FigureModel.turn((FigureModel.X, -0.10 + 0.01 * math.sin(2 * math.pi * share)))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def strike(share: float) -> tuple:
        """The right arm lifts the pole behind the shoulder, swings it across the front and comes back."""
        swing = FigureModel.keys(((0.0, 0.0), (0.28, -1.0), (0.52, 1.0), (0.68, 0.9), (1.0, 0.0)), share)
        lift = FigureModel.keys(((0.0, 0.0), (0.28, 1.0), (0.52, 0.55), (1.0, 0.0)), share)
        turns = LamplighterModel.arms(1.15 - 0.75 * lift, 0.3 * lift, 0.35 + 0.95 * max(swing, 0.0) + 0.5 * lift, 0.35)
        turns["UpperArmR"] = FigureModel.multiply(FigureModel.turn((FigureModel.Y, 0.9 * swing)), turns["UpperArmR"])
        turns["Spine"] = FigureModel.turn((FigureModel.Y, 0.55 * swing), (FigureModel.X, 0.10 * lift))
        turns["Head"] = FigureModel.turn((FigureModel.Y, -0.35 * swing))
        return turns, (0.0, 0.0, 0.0)

    @staticmethod
    def cheer(share: float) -> tuple:
        phase = 2 * math.pi * share
        hop = abs(math.sin(phase))
        turns = LamplighterModel.arms(-0.85 + 0.2 * math.sin(2 * phase), 0.1, 0.1, 0.2)
        turns |= LamplighterModel.legs(0.35 * hop, 0.35 * hop, 0.7 * hop, 0.7 * hop)
        turns["Head"] = FigureModel.turn((FigureModel.X, -0.18))
        return turns, (0.0, 0.10 * hop, 0.0)

    @staticmethod
    def main() -> None:
        model = LamplighterModel()
        model.build_coat()
        model.build_head()
        model.build_limbs()
        clips = [("idle", 3.0, True, model.idle), ("run", 0.6, True, model.run), ("leap", 0.8, True, model.leap), ("swim", 1.2, True, model.swim)]
        clips += [("sit", 3.0, True, model.sit), ("carry", 2.0, True, model.carry), ("strike", 0.5, False, model.strike), ("cheer", 0.8, True, model.cheer)]
        data = model.rigged_glb("Lamplighter", clips)
        LamplighterModel.OUTPUT.write_bytes(data)
        print(f"Wrote `{LamplighterModel.OUTPUT.name}` with {len(data)} bytes.")


if __name__ == "__main__":
    LamplighterModel.main()
