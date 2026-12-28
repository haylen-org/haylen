"""Writes the animals of the island and the balloon that brings the sheep into `content/models/`.

Every animal looks along the positive `z` of glTF and carries how its legs, wings and tail move in its texture coordinates, so one shader walks, flies and swims them all. Blender runs it from the repository without a window, and every run writes the same models:

`PYTHONPATH=tools:samples/xr/tabletop-island/tools /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-use-system-env --python samples/xr/tabletop-island/tools/write-residents.py`
"""

import math
from collections.abc import Callable
from pathlib import Path

from mathutils import Matrix, Vector
from toy_mesh import ToyMesh

from haylen_art.blender_model import BlenderModel


class ResidentModels:
    """Builds the animals at the size they have on the table, with their feet, or the line where they float, at the origin."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models"

    WOOL = (0.99, 0.96, 0.90)
    WOOL_DARK = (0.80, 0.76, 0.80)
    FACE = (0.29, 0.28, 0.40)
    WHITE = (0.99, 0.98, 0.95)
    SHADE = (0.76, 0.80, 0.88)
    INK = (0.12, 0.11, 0.20)
    ORANGE = (1.0, 0.62, 0.20)
    CRAB = (0.94, 0.36, 0.28)
    CRAB_DARK = (0.72, 0.20, 0.24)
    WHALE = (0.30, 0.50, 0.76)
    WHALE_DARK = (0.18, 0.31, 0.56)
    BALLOON = (0.95, 0.33, 0.33)
    PINK = (0.98, 0.62, 0.66)

    @staticmethod
    def main() -> None:
        models = {
            "sheep": ResidentModels.sheep,
            "duck": ResidentModels.duck,
            "crab": ResidentModels.crab,
            "gull": ResidentModels.gull,
            "whale": ResidentModels.whale,
            "balloon": ResidentModels.balloon,
        }
        ResidentModels.FOLDER.mkdir(parents=True, exist_ok=True)
        for name, build in models.items():
            ToyMesh.write(ResidentModels.FOLDER, name, build)

    @staticmethod
    def leg(hip: float, reach: float, phase: float) -> Callable:
        """How a leg swings around its hip: its foot goes `reach` meters forward and back, and lifts a little on its way forward."""

        def motion(point: Vector) -> tuple:
            share = min(max((hip - point.z) / hip, 0.0), 1.0)
            return (reach * share, phase, 0.0, 0.0)

        return motion

    @staticmethod
    def add_eyes(toy: ToyMesh, side: float, front: float, height: float, size: float) -> None:
        for way in (-1, 1):
            toy.add_round(ToyMesh.ball((way * side, front, height), (size * 0.8, size * 0.55, size), 6, 4), ResidentModels.INK)
            toy.add_round(ToyMesh.ball((way * side * 0.94 - way * size * 0.1, front - size * 0.38, height + size * 0.38), size * 0.3, 4, 2), ResidentModels.WHITE)

    @staticmethod
    def sheep() -> ToyMesh:
        """A sheep 27 millimeters long: a round fleece on four short legs, with a big dark face and ears that hang."""
        toy = ToyMesh()
        lumps = [((0, 0.001, 0.0145), 0.0078), ((0, -0.0055, 0.0150), 0.0066), ((0, 0.0075, 0.0145), 0.0064)]
        lumps += [((side * 0.0045, along, 0.0140 + 0.001 * (index % 2)), 0.0055) for index, along in enumerate((-0.005, 0.002, 0.008)) for side in (-1, 1)]
        lumps += [((side * 0.0026, along, 0.0202), 0.0044) for along in (-0.0055, 0.001, 0.0072) for side in (-1, 1)]
        fleece = ToyMesh.grown([ToyMesh.ball(center, radius) for center, radius in lumps], 0.0008, 240, 3)
        toy.add_round(fleece, ToyMesh.two_tone(ResidentModels.WOOL, ResidentModels.WOOL_DARK, 0.007, 0.024))
        toy.add_round(ToyMesh.ball((0, 0.0142, 0.0165), (0.0024, 0.0026, 0.0026), 6, 4), ResidentModels.WOOL)
        toy.add_round(
            ToyMesh.ball((0, -0.0138, 0.0182), (0.0048, 0.0052, 0.0050), 9, 6, Matrix.Rotation(0.25, 4, "X")),
            ToyMesh.two_tone(ToyMesh.blend(ResidentModels.FACE, (1, 1, 1), 0.10), ResidentModels.FACE, 0.013, 0.023),
        )
        toy.add_round(ToyMesh.ball((0, -0.0120, 0.0228), (0.0042, 0.0038, 0.0028), 7, 4), ResidentModels.WOOL)
        for side in (-1, 1):
            toy.add_round(ToyMesh.ball((side * 0.0062, -0.0125, 0.0188), (0.0031, 0.0013, 0.0016), 6, 3, Matrix.Rotation(side * 0.45, 4, "Y")), ResidentModels.FACE)
            for along, phase in ((-0.0060, 0.0 if side > 0 else 0.5), (0.0070, 0.5 if side > 0 else 0.0)):
                toy.add(BlenderModel.cylinder(0.0017, 0.0095, 5, Matrix.Translation((side * 0.0038, along, 0.00475)), 0, 0.0016), ResidentModels.FACE, ResidentModels.leg(0.0095, 0.0036, phase))
        ResidentModels.add_eyes(toy, 0.0027, -0.0184, 0.0192, 0.0014)
        return toy

    @staticmethod
    def duck() -> ToyMesh:
        """A white duck 17 millimeters long that floats with its belly under the water line, with a tail that wags."""
        toy = ToyMesh()
        lumps = [
            ((0, 0.0010, 0.0018), (0.0050, 0.0074, 0.0040)),
            ((0, 0.0066, 0.0042), (0.0026, 0.0040, 0.0022)),
            ((0, -0.0048, 0.0050), (0.0027, 0.0028, 0.0050)),
            ((0, -0.0056, 0.0098), (0.0036, 0.0038, 0.0036)),
        ]
        body = ToyMesh.grown([ToyMesh.ball(center, radii) for center, radii in lumps], 0.0006, 200, 3)

        def wag(point: Vector) -> tuple:
            return (0.0, 0.0, 0.0, max(point.y - 0.005, 0.0) * 0.35)

        toy.add_round(body, ToyMesh.two_tone(ResidentModels.WHITE, ResidentModels.SHADE, -0.001, 0.010), wag)
        for side in (-1, 1):
            toy.add_round(
                ToyMesh.ball((side * 0.0047, 0.0020, 0.0032), (0.0012, 0.0046, 0.0025), 6, 4, Matrix.Rotation(-0.2, 4, "X")), ToyMesh.two_tone(ResidentModels.WHITE, ResidentModels.SHADE, 0.0, 0.006)
            )
        toy.add_round(ToyMesh.ball((0, -0.0100, 0.0090), (0.0021, 0.0027, 0.0009), 6, 3), ResidentModels.ORANGE)
        ResidentModels.add_eyes(toy, 0.0024, -0.0081, 0.0108, 0.0010)
        return toy

    @staticmethod
    def crab() -> ToyMesh:
        """A crab 20 millimeters wide with eyes on stalks, six legs that scuttle sideways and two claws that it lifts."""
        toy = ToyMesh()
        toy.add_round(ToyMesh.ball((0, 0, 0.0052), (0.0066, 0.0048, 0.0036), 10, 6), ToyMesh.two_tone(ResidentModels.CRAB, ResidentModels.CRAB_DARK, 0.001, 0.008))
        for side in (-1, 1):
            for index, along in enumerate((-0.0018, 0.0010, 0.0036)):
                points = [(side * 0.0055, along, 0.0045), (side * 0.0088, along * 1.5, 0.0052), (side * 0.0104, along * 1.9, 0.0002)]
                toy.add_round(
                    BlenderModel.tube(points, [0.0010, 0.0010, 0.0004], 4, 1),
                    ResidentModels.CRAB_DARK,
                    lambda point, phase=index * 0.33 + (0.5 if side > 0 else 0): (0.0, phase, max(0.0, abs(point.x) - 0.0055) * 0.35, max(0.0, abs(point.x) - 0.0055) * 0.25),
                )

            def lift(point: Vector) -> tuple:
                return (0.0, 0.0, max(0.0, -point.y - 0.002) * 0.16, 0.0)

            toy.add_round(
                BlenderModel.tube([(side * 0.0050, -0.0024, 0.0050), (side * 0.0078, -0.0050, 0.0056), (side * 0.0070, -0.0078, 0.0072)], [0.0012, 0.0013, 0.0012], 5, 1), ResidentModels.CRAB, lift
            )
            for finger, turn in ((-1, 0.5), (1, -0.35)):
                toy.add_round(ToyMesh.ball((side * 0.0062 + finger * 0.0011, -0.0098, 0.0082), (0.0013, 0.0030, 0.0018), 6, 4, Matrix.Rotation(turn, 4, "Z")), ResidentModels.CRAB, lift)
            toy.add_round(BlenderModel.tube([(side * 0.0019, -0.0030, 0.0076), (side * 0.0022, -0.0035, 0.0104)], [0.0006, 0.0006], 4, 1), ResidentModels.CRAB_DARK)
            toy.add_round(ToyMesh.ball((side * 0.0022, -0.0036, 0.0112), 0.0015, 6, 4), ResidentModels.WHITE)
            toy.add_round(ToyMesh.ball((side * 0.0022, -0.0048, 0.0113), (0.0008, 0.0005, 0.0009), 5, 3), ResidentModels.INK)
        return toy

    @staticmethod
    def gull() -> ToyMesh:
        """A gull with a span of 40 millimeters whose wings beat, the tips the farthest."""
        toy = ToyMesh()
        lumps = [((0, 0, 0), (0.0032, 0.0082, 0.0031)), ((0, -0.0072, 0.0018), (0.0026, 0.0030, 0.0026)), ((0, 0.0092, 0.0004), (0.0026, 0.0046, 0.0009))]
        toy.add_round(ToyMesh.grown([ToyMesh.ball(center, radii) for center, radii in lumps], 0.0006, 180, 3), ToyMesh.two_tone(ResidentModels.WHITE, ResidentModels.SHADE, -0.003, 0.003))
        toy.add(BlenderModel.cylinder(0.0009, 0.0040, 5, Matrix.Translation((0, -0.0112, 0.0014)) @ Matrix.Rotation(math.pi / 2, 4, "X"), 0, 0.0003), ResidentModels.ORANGE)
        for side in (-1, 1):
            points = [(side * 0.0015, -0.0005, 0.0012), (side * 0.0080, -0.0022, 0.0030), (side * 0.0145, -0.0004, 0.0030), (side * 0.0205, 0.0044, 0.0018)]
            wing = ToyMesh.leaf(points, [0.0072, 0.0068, 0.0048], 0.0009)
            toy.add(
                wing,
                lambda point, normal: ToyMesh.blend(ResidentModels.SHADE, ResidentModels.INK, (abs(point.x) - 0.0165) * 700),
                lambda point: (0.0, 0.0, max(0.0, abs(point.x) - 0.0015) * 0.62, 0.0),
            )
        ResidentModels.add_eyes(toy, 0.0018, -0.0088, 0.0026, 0.0008)
        return toy

    @staticmethod
    def whale() -> ToyMesh:
        """A whale 96 millimeters long with a pale belly and a tail that beats up and down."""
        toy = ToyMesh()
        lumps = [((0, -0.016, 0), (0.0165, 0.0240, 0.0145)), ((0, 0.008, 0.0005), (0.0120, 0.0240, 0.0105)), ((0, 0.030, 0.0030), (0.0058, 0.0180, 0.0052))]

        def beat(point: Vector) -> tuple:
            return (0.0, 0.0, max(0.0, point.y - 0.004) ** 1.5 * 1.1, 0.0)

        body = ToyMesh.grown([ToyMesh.ball(center, radii, 16, 12) for center, radii in lumps], 0.0018, 420, 5)

        def paint(point: Vector, normal: Vector) -> tuple:
            if point.z < -0.0035 - 0.06 * max(point.y, 0) and point.y < 0.02:
                return ToyMesh.blend(ResidentModels.SHADE, ResidentModels.WHITE, 0.6)
            return ToyMesh.blend(ResidentModels.WHALE_DARK, ResidentModels.WHALE, normal.z * 1.2 + 0.4)

        toy.add_round(body, paint, beat)
        for side in (-1, 1):
            fluke = [(0, 0.044, 0.0045), (side * 0.0085, 0.0500, 0.0058), (side * 0.0165, 0.0570, 0.0062)]
            toy.add(ToyMesh.leaf(fluke, [0.0105, 0.0100], 0.0022), ResidentModels.WHALE_DARK, beat)
            fin = [(side * 0.0130, -0.0130, -0.0062), (side * 0.0215, -0.0080, -0.0098), (side * 0.0265, -0.0010, -0.0112)]
            toy.add(ToyMesh.leaf(fin, [0.0100, 0.0085], 0.0020), ResidentModels.WHALE_DARK)
        ResidentModels.add_eyes(toy, 0.0140, -0.0268, 0.0002, 0.0018)
        return toy

    @staticmethod
    def balloon() -> ToyMesh:
        """The balloon that carries a sheep, 26 millimeters wide on a string, whose end is the origin."""
        toy = ToyMesh()
        toy.add(BlenderModel.lathe([(0, 0.0340), (0.0030, 0.0352), (0.0092, 0.0440), (0.0126, 0.0530), (0.0120, 0.0612), (0.0076, 0.0668), (0, 0.0686)], 14), ResidentModels.balloon_paint)
        toy.add(BlenderModel.cylinder(0.0014, 0.0020, 5, Matrix.Translation((0, 0, 0.0332)), 0, 0.0005), ResidentModels.CRAB_DARK)
        toy.add_round(BlenderModel.tube([(0, 0, 0), (0, 0, 0.0330)], [0.00035, 0.00035], 3, 1), ResidentModels.INK)
        return toy

    @staticmethod
    def balloon_paint(point: Vector, normal: Vector) -> tuple:
        shine = (normal - Vector((-0.5, -0.55, 0.67))).length
        if shine < 0.34:
            return ToyMesh.blend(ResidentModels.BALLOON, (1, 1, 1), 0.65)
        return ToyMesh.blend(ResidentModels.CRAB_DARK, ResidentModels.BALLOON, normal.z + 0.75)


if __name__ == "__main__":
    ResidentModels.main()
