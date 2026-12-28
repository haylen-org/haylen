"""Writes the things around the island into `content/models/`: the cloud, the sun, the moon, the arch that they travel on, the bowl of seeds and a seed, the cottage, the wooden base, the table and the terrace.

Blender runs it from the repository without a window, and every run writes the same models:

`PYTHONPATH=tools:samples/xr/tabletop-island/tools /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-use-system-env --python samples/xr/tabletop-island/tools/write-things.py`
"""

import math
import random
from pathlib import Path

from mathutils import Matrix, Vector
from toy_mesh import ToyMesh

from haylen_art.blender_model import BlenderModel


class ThingModels:
    """Builds the things that a person holds and what the island stands on. The parts that glow at night carry 1 in the first number of their texture coordinates."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models"

    CLOUD = (1.0, 1.0, 1.0)
    CLOUD_DARK = (0.72, 0.80, 0.93)
    SUN = (1.0, 0.80, 0.24)
    SUN_DARK = (1.0, 0.60, 0.16)
    MOON = (0.98, 0.95, 0.84)
    MOON_DARK = (0.80, 0.78, 0.82)
    BRASS = (1.0, 0.67, 0.33)
    WOOD = (0.66, 0.44, 0.28)
    WOOD_DARK = (0.46, 0.29, 0.20)
    WOOD_LIGHT = (0.80, 0.58, 0.38)
    WALNUT = (0.44, 0.31, 0.29)
    WALNUT_LIGHT = (0.55, 0.39, 0.34)
    SEED = (0.72, 0.46, 0.24)
    SPROUT = (0.52, 0.80, 0.32)
    CREAM = (0.99, 0.93, 0.80)
    ROOF = (0.90, 0.36, 0.28)
    ROOF_DARK = (0.72, 0.23, 0.24)
    STONE = (0.68, 0.66, 0.74)
    GLASS = (1.0, 0.86, 0.52)
    DECK = (0.62, 0.50, 0.47)
    DECK_DARK = (0.52, 0.41, 0.41)
    ROPE = (0.90, 0.80, 0.62)

    @staticmethod
    def main() -> None:
        models = {
            "cloud": ThingModels.cloud,
            "sun": ThingModels.sun,
            "moon": ThingModels.moon,
            "arch": ThingModels.arch,
            "bowl": ThingModels.bowl,
            "seed": ThingModels.seed,
            "cottage": ThingModels.cottage,
            "base": ThingModels.base,
            "table": ThingModels.table,
            "terrace": ThingModels.terrace,
        }
        ThingModels.FOLDER.mkdir(parents=True, exist_ok=True)
        for name, build in models.items():
            ToyMesh.write(ThingModels.FOLDER, name, build)

    @staticmethod
    def glow(point: Vector) -> tuple:
        return (1.0, 0.0, 0.0, 0.0)

    @staticmethod
    def cloud() -> ToyMesh:
        """A cloud 130 millimeters wide, flat below and round above."""
        toy = ToyMesh()
        lumps = [
            ((0, 0, 0.012), 0.032),
            ((0.032, 0.002, 0.004), 0.024),
            ((-0.033, 0.003, 0.003), 0.025),
            ((0.012, -0.016, 0.004), 0.024),
            ((-0.014, 0.017, 0.006), 0.024),
            ((0.050, 0, -0.004), 0.015),
            ((-0.052, 0, -0.004), 0.014),
            ((-0.017, -0.012, 0.016), 0.022),
        ]
        skin = ToyMesh.grown([ToyMesh.ball(center, radius, 16, 12) for center, radius in lumps], 0.0030, 1100, 5)
        for vertex in skin.verts:
            if vertex.co.z < -0.010:
                vertex.co.z = -0.010 + (vertex.co.z + 0.010) * 0.25
        toy.add(skin, ToyMesh.two_tone(ThingModels.CLOUD, ThingModels.CLOUD_DARK, -0.012, 0.030))
        return toy

    @staticmethod
    def sun() -> ToyMesh:
        """A sun 56 millimeters wide: a round ball with ten soft rays around it that face the front."""
        toy = ToyMesh()
        toy.add(ToyMesh.ball((0, 0, 0), 0.0165, 24, 16), ThingModels.SUN, ThingModels.glow)
        for ray in range(10):
            turn = Matrix.Rotation(math.tau * ray / 10, 4, "Y")
            reach = 0.0265 if ray % 2 else 0.0238
            toy.add(ToyMesh.ball(tuple(turn @ Vector((0, 0, reach * 0.88))), (0.0028, 0.0028, 0.0050), 10, 7, turn), ThingModels.SUN_DARK, ThingModels.glow)
        return toy

    @staticmethod
    def moon() -> ToyMesh:
        """A moon 34 millimeters wide with a few flat craters."""
        toy = ToyMesh()
        craters = [
            (Vector((0.3, -0.85, 0.42)).normalized(), 0.36),
            (Vector((-0.45, -0.82, -0.2)).normalized(), 0.30),
            (Vector((0.25, -0.9, -0.42)).normalized(), 0.22),
            (Vector((-0.2, -0.75, 0.68)).normalized(), 0.20),
            (Vector((0.6, 0.7, 0.1)).normalized(), 0.35),
        ]

        def paint(point: Vector, normal: Vector) -> tuple:
            return ThingModels.MOON_DARK if any((normal - way).length < size for way, size in craters) else ThingModels.MOON

        toy.add(ToyMesh.ball((0, 0, 0), 0.0170, 32, 24), paint, ThingModels.glow)
        return toy

    @staticmethod
    def arch() -> ToyMesh:
        """The brass arch over the island, a half ring of 0.5 meters in the plane of `x` and `z` with a knob at each hour, whose feet stand at the height of its middle."""
        toy = ToyMesh()
        points = [(0.5 * math.cos(math.pi * step / 24), 0, 0.5 * math.sin(math.pi * step / 24)) for step in range(25)]
        toy.add(BlenderModel.tube(points[::2], [0.0044] * 13, 12), ThingModels.BRASS)
        for hour in range(1, 12):
            angle = math.pi * hour / 12
            size = 0.0080 if hour % 3 == 0 else 0.0062
            toy.add(ToyMesh.ball((0.5 * math.cos(angle), 0, 0.5 * math.sin(angle)), size, 12, 8), ThingModels.BRASS)
        for side in (-1, 1):
            foot = [(0, -0.138), (0.020, -0.138), (0.020, -0.133), (0.0095, -0.127), (0.0055, -0.110), (0.0050, -0.012), (0.0085, -0.004), (0.0075, 0.004), (0, 0.007)]
            toy.add(BlenderModel.lathe(foot, 16, Matrix.Translation((side * 0.5, 0, 0))), ThingModels.BRASS)
        return toy

    @staticmethod
    def bowl() -> ToyMesh:
        """A wooden bowl 68 millimeters wide with a heap of seeds."""
        toy = ToyMesh()
        profile = [(0, 0), (0.017, 0), (0.019, 0.004), (0.030, 0.013), (0.0335, 0.024), (0.0320, 0.0255), (0.0300, 0.0240), (0.026, 0.0165), (0, 0.0150)]
        toy.add(BlenderModel.lathe(profile, 28), lambda point, normal: ToyMesh.blend(ThingModels.WOOD_DARK, ThingModels.WOOD_LIGHT, point.z * 38 + 0.05))
        chance = random.Random(2)
        for index in range(26):
            angle, reach = index * 2.4, 0.0042 * math.sqrt(index)
            height = 0.0245 - (reach / 0.0215) ** 2 * 0.0065
            turn = Matrix.Rotation(chance.uniform(0, 6), 4, "Z") @ Matrix.Rotation(chance.uniform(0.6, 1.4), 4, "X")
            tone = ToyMesh.blend(ThingModels.SEED, ThingModels.WOOD_LIGHT, chance.uniform(0, 0.8))
            toy.add(ToyMesh.ball((reach * math.cos(angle), reach * math.sin(angle), height), (0.0030, 0.0030, 0.0042), 8, 6, turn), tone)
        return toy

    @staticmethod
    def seed() -> ToyMesh:
        """A seed 11 millimeters tall with two first leaves."""
        toy = ToyMesh()
        toy.add(ToyMesh.ball((0, 0, 0.0040), (0.0034, 0.0034, 0.0042), 12, 8), ToyMesh.two_tone(ThingModels.WOOD_LIGHT, ThingModels.SEED, 0, 0.008))
        for side in (-1, 1):
            toy.add(ToyMesh.leaf([(0, 0, 0.0075), (side * 0.0028, 0, 0.0108), (side * 0.0062, 0, 0.0112)], [0.0010, 0.0036, 0.0005], 0.0006, 0.2), ThingModels.SPROUT)
        return toy

    @staticmethod
    def cottage() -> ToyMesh:
        """A cottage 40 millimeters wide with a red roof, a round door and windows that light at night."""
        toy = ToyMesh()
        toy.add(ToyMesh.block((0.034, 0.028, 0.012), 0.0015, Matrix.Translation((0, 0, -0.003))), ThingModels.STONE)
        toy.add(ToyMesh.block((0.031, 0.025, 0.020), 0.0012, Matrix.Translation((0, 0, 0.011))), ThingModels.CREAM)
        gable = BlenderModel.loft([[Vector((x, -0.0123, 0.0195)), Vector((x, 0.0123, 0.0195)), Vector((x, 0, 0.0330))] for x in (-0.0150, 0.0150)])
        toy.add(gable, ThingModels.CREAM)
        for side in (-1, 1):
            for row in range(4):
                share = (row + 0.5) / 4
                tilt = Matrix.Rotation(-side * 0.80, 4, "X")
                board = ToyMesh.block((0.0375, 0.0066, 0.0024), 0.0009, Matrix.Translation((0, side * 0.0168 * share, 0.0360 - 0.0175 * share)) @ tilt)
                toy.add(board, ThingModels.ROOF if row % 2 else ThingModels.ROOF_DARK)
        toy.add(ToyMesh.block((0.0385, 0.0032, 0.0028), 0.0010, Matrix.Translation((0, 0, 0.0364))), ThingModels.WOOD_DARK)
        toy.add(ToyMesh.block((0.0055, 0.0055, 0.0130), 0.0009, Matrix.Translation((0.0090, 0.0060, 0.0350))), ThingModels.STONE)
        toy.add(ToyMesh.block((0.0072, 0.0072, 0.0020), 0.0007, Matrix.Translation((0.0090, 0.0060, 0.0415))), ThingModels.STONE)
        for door, size in ((ThingModels.WOOD_DARK, (0.0100, 0.0020, 0.0142)), (ThingModels.WOOD, (0.0080, 0.0032, 0.0128))):
            toy.add(ToyMesh.block(size, 0.0009, Matrix.Translation((0, -0.0125, 0.0088))), door)
        toy.add(ToyMesh.ball((0.0024, -0.0146, 0.0088), 0.0007, 6, 5), ThingModels.BRASS)
        for side in (-1, 1):
            ThingModels.add_window(toy, Matrix.Translation((side * 0.0103, -0.0125, 0.0118)))
            ThingModels.add_window(toy, Matrix.Translation((side * 0.0155, 0.0010, 0.0118)) @ Matrix.Rotation(side * math.pi / 2, 4, "Z"))
        return toy

    @staticmethod
    def add_window(toy: ToyMesh, place: Matrix) -> None:
        toy.add(ToyMesh.block((0.0076, 0.0014, 0.0076), 0.0005, place), ThingModels.WOOD_DARK)
        toy.add(ToyMesh.block((0.0056, 0.0022, 0.0056), 0.0003, place), ThingModels.GLASS, ThingModels.glow)
        for bar in ((0.0056, 0.0028, 0.0007), (0.0007, 0.0028, 0.0056)):
            toy.add(ToyMesh.block(bar, 0.0002, place), ThingModels.WOOD_DARK)

    @staticmethod
    def base() -> ToyMesh:
        """The turned wooden base that holds the block, from the table at -0.138 up to a lip around the foot of its cut."""
        toy = ToyMesh()
        profile = [
            (0, -0.138),
            (0.426, -0.138),
            (0.440, -0.134),
            (0.443, -0.127),
            (0.434, -0.120),
            (0.426, -0.116),
            (0.424, -0.110),
            (0.427, -0.104),
            (0.425, -0.099),
            (0.418, -0.096),
            (0.406, -0.096),
            (0.402, -0.099),
            (0.402, -0.108),
            (0, -0.108),
        ]

        def paint(point: Vector, normal: Vector) -> tuple:
            if -0.1215 < point.z < -0.1085:
                return ThingModels.WOOD_DARK
            return ToyMesh.blend(ThingModels.WOOD, ThingModels.WOOD_LIGHT, normal.z * 0.8 + 0.1)

        toy.add(BlenderModel.lathe(profile, 96), paint)
        return toy

    @staticmethod
    def table() -> ToyMesh:
        """The round table 1.3 meters wide whose top lies at -0.138, on a turned leg that ends on the floor at -0.89."""
        toy = ToyMesh()
        top = [(0, -0.183), (0.60, -0.183), (0.640, -0.179), (0.652, -0.167), (0.652, -0.153), (0.642, -0.142), (0.625, -0.138), (0, -0.138)]
        toy.add(BlenderModel.lathe(top, 96), lambda point, normal: ThingModels.boards(point.x, 0.108, ThingModels.WALNUT, ThingModels.WALNUT_LIGHT))
        leg = [
            (0, -0.89),
            (0.250, -0.89),
            (0.262, -0.878),
            (0.250, -0.858),
            (0.120, -0.830),
            (0.072, -0.770),
            (0.060, -0.630),
            (0.088, -0.470),
            (0.096, -0.390),
            (0.070, -0.270),
            (0.150, -0.193),
            (0.180, -0.183),
            (0, -0.183),
        ]
        toy.add(BlenderModel.lathe(leg, 40), lambda point, normal: ToyMesh.blend(ThingModels.WOOD_DARK, ThingModels.WOOD, normal.z * 0.5 + 0.4))
        return toy

    @staticmethod
    def boards(across: float, width: float, first: tuple, second: tuple) -> tuple:
        """The tone of the board that a point lies on, which differs a little from its neighbors."""
        board = math.floor(across / width)
        tone = (math.sin(board * 12.9898) * 43758.5453) % 1.0
        return ToyMesh.blend(first, second, 0.15 + 0.5 * tone)

    @staticmethod
    def terrace() -> ToyMesh:
        """The round terrace 5.6 meters wide around the table: boards at the floor, a rim, and posts with a rope, with a lantern on one of the four corners each."""
        toy = ToyMesh()
        radius, width = 2.8, 0.2
        count = round(2 * radius / width)
        for board in range(count):
            left = -radius + board * width
            inner = min(abs(left), abs(left + width))
            length = 2 * math.sqrt(max(radius**2 - inner**2, 0.04))
            tone = ThingModels.boards(left + 0.01, width, ThingModels.DECK_DARK, ThingModels.DECK)
            toy.add(ToyMesh.block((width - 0.008, length, 0.04), 0.004, Matrix.Translation((left + width / 2, 0, -0.91))), tone)
        rim = [(radius - 0.06, -0.99), (radius + 0.06, -0.99), (radius + 0.07, -0.93), (radius + 0.06, -0.865), (radius - 0.05, -0.865), (radius - 0.06, -0.89), (radius - 0.06, -0.99)]
        toy.add(ThingModels.ring(rim, 72), ThingModels.WOOD_DARK)
        posts = 12
        for post in range(posts):
            angle = math.tau * (post + 0.5) / posts
            place = Vector((radius * math.cos(angle), radius * math.sin(angle), 0))
            toy.add(BlenderModel.cylinder(0.045, 0.92, 14, Matrix.Translation((place.x, place.y, -0.43)), 0.008, 0.038), ThingModels.WOOD)
            toy.add(ToyMesh.ball((place.x, place.y, 0.045), 0.052, 14, 9), ThingModels.WOOD_LIGHT)
            following = math.tau * (post + 1.5) / posts
            ahead = Vector((radius * math.cos(following), radius * math.sin(following), 0))
            for height in (-0.06, -0.41):
                rope = [tuple(place.lerp(ahead, step / 6) + Vector((0, 0, height - 0.10 * math.sin(math.pi * step / 6)))) for step in range(7)]
                toy.add(BlenderModel.tube(rope[::1], [0.011] * 7, 6), ThingModels.ROPE)
            if post % 3 == 1:
                ThingModels.add_lantern(toy, place)
        return toy

    @staticmethod
    def add_lantern(toy: ToyMesh, place: Vector) -> None:
        """Adds a round paper lantern on the post at a place, smooth enough to look at from beside it."""
        center, radius = 0.185, 0.074
        globe = [(radius * math.sin(math.pi * step / 16), center - 0.055 * math.cos(math.pi * step / 16)) for step in range(17)]
        globe[0], globe[-1] = (0, globe[0][1]), (0, globe[-1][1])
        stands = Matrix.Translation((place.x, place.y, 0))
        toy.add(BlenderModel.cylinder(0.022, 0.05, 16, Matrix.Translation((place.x, place.y, 0.11)), 0.004), ThingModels.WOOD_DARK)
        toy.add(BlenderModel.lathe(globe, 32, stands), ThingModels.GLASS, ThingModels.glow)
        for height in (0.132, 0.238):
            toy.add(BlenderModel.cylinder(0.030, 0.014, 20, Matrix.Translation((place.x, place.y, height)), 0.003), ThingModels.WOOD_DARK)

    @staticmethod
    def ring(profile: list, segments: int) -> object:
        """A closed profile of `(radius, height)` turned around `z`."""
        part = ToyMesh.ball((0, 0, 0), 1.0, 3, 2)
        part.clear()
        rings = []
        for segment in range(segments):
            angle = math.tau * segment / segments
            rings.append([part.verts.new((radius * math.cos(angle), radius * math.sin(angle), height)) for radius, height in profile[:-1]])
        for segment, ring in enumerate(rings):
            following = rings[(segment + 1) % segments]
            for step in range(len(ring)):
                after = (step + 1) % len(ring)
                part.faces.new((ring[step], following[step], following[after], ring[after]))
        return part


if __name__ == "__main__":
    ThingModels.main()
