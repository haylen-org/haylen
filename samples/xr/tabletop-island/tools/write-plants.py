"""Writes the plants of the island into `content/models/`: the round tree, the palm, the pine, the flowers, the water lily, the cactus, the coral and the tuft of grass.

Blender runs it from the repository without a window, and every run writes the same models:

`PYTHONPATH=tools:samples/xr/tabletop-island/tools /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-use-system-env --python samples/xr/tabletop-island/tools/write-plants.py`
"""

import math
import random
from pathlib import Path
from typing import ClassVar

import bmesh
from mathutils import Matrix, Vector
from toy_mesh import ToyMesh

from haylen_art.blender_model import BlenderModel


class PlantModels:
    """Builds the plants at the size they have on the table, with their roots at the origin."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models"

    LEAF = (0.49, 0.78, 0.29)
    LEAF_DARK = (0.20, 0.50, 0.27)
    PINE = (0.30, 0.62, 0.40)
    PINE_DARK = (0.12, 0.36, 0.31)
    TRUNK = (0.60, 0.41, 0.27)
    TRUNK_DARK = (0.40, 0.26, 0.20)
    PALM_TRUNK = (0.76, 0.57, 0.37)
    COCONUT = (0.38, 0.24, 0.17)
    CACTUS = (0.45, 0.74, 0.42)
    CACTUS_DARK = (0.21, 0.50, 0.35)
    CREAM = (0.99, 0.94, 0.80)
    YELLOW = (1.0, 0.79, 0.24)
    PINK = (0.98, 0.52, 0.62)
    PETALS: ClassVar[list[tuple]] = [(0.99, 0.97, 0.93), (0.98, 0.50, 0.58), (1.0, 0.80, 0.28), (0.62, 0.50, 0.92), (0.99, 0.62, 0.36)]
    CORAL = (0.99, 0.53, 0.42)
    CORAL_LIGHT = (1.0, 0.76, 0.62)

    @staticmethod
    def main() -> None:
        models = {
            "tree": PlantModels.tree,
            "palm": PlantModels.palm,
            "pine": PlantModels.pine,
            "flowers": PlantModels.flowers,
            "lily": PlantModels.lily,
            "cactus": PlantModels.cactus,
            "coral": PlantModels.coral,
            "tuft": PlantModels.tuft,
        }
        PlantModels.FOLDER.mkdir(parents=True, exist_ok=True)
        for name, build in models.items():
            ToyMesh.write(PlantModels.FOLDER, name, build)

    @staticmethod
    def tree() -> ToyMesh:
        """A round tree 46 millimeters tall: a short trunk with two roots of branches and a crown of soft lumps."""
        toy = ToyMesh()
        toy.add_round(
            BlenderModel.tube([(0, 0, -0.004), (0.0004, 0, 0.006), (-0.0004, 0, 0.014), (0, 0, 0.022)], [0.0042, 0.0028, 0.0024, 0.0022], 5, 1),
            ToyMesh.two_tone(PlantModels.TRUNK, PlantModels.TRUNK_DARK, 0, 0.02),
        )
        lumps = [
            ((0, 0, 0.031), 0.0125),
            ((0.0085, 0.002, 0.026), 0.0085),
            ((-0.008, 0.003, 0.0265), 0.0088),
            ((0.001, -0.008, 0.026), 0.0086),
            ((0.001, 0.0085, 0.028), 0.0082),
            ((-0.002, 0.0, 0.040), 0.0078),
        ]
        crown = ToyMesh.grown([ToyMesh.ball(center, radius) for center, radius in lumps], 0.0013, 200)
        toy.add_round(crown, ToyMesh.two_tone(PlantModels.LEAF, PlantModels.LEAF_DARK, 0.017, 0.044))
        return toy

    @staticmethod
    def palm() -> ToyMesh:
        """A palm 52 millimeters tall that leans over the beach, with seven fronds and three coconuts."""
        toy = ToyMesh()
        path = [(0.011 * (step / 10) ** 1.8, 0, -0.004 + 0.046 * step / 10) for step in range(11)]
        radii = [0.0034 - 0.0014 * step / 10 + (0.0003 if step % 2 else 0) for step in range(11)]
        toy.add_round(BlenderModel.tube(path[::2], radii[::2], 5, 2), lambda point, normal: ToyMesh.blend(PlantModels.PALM_TRUNK, PlantModels.TRUNK, math.floor(point.z / 0.0035) % 2 * 0.55))
        crown = Vector(path[-1])
        for frond in range(7):
            angle = math.tau * frond / 7 + 0.15 * (frond % 2)
            reach, rise = 0.023 + 0.003 * (frond % 3), 0.0085 if frond % 2 else 0.0055
            way = Vector((math.cos(angle), math.sin(angle), 0))
            points = [crown + way * reach * share + Vector((0, 0, rise * math.sin(share * 2.5) - 0.012 * share**2.6)) for share in (0, 0.3, 0.66, 1.0)]
            toy.add(ToyMesh.leaf(points, [0.0030, 0.0094, 0.0082], 0.0009, -0.42), PlantModels.frond_paint(crown))
        for nut in range(3):
            angle = nut * 2.1 + 0.5
            toy.add_round(ToyMesh.ball((crown.x + 0.0028 * math.cos(angle), 0.0028 * math.sin(angle), crown.z - 0.0022), 0.0021, 5, 3), PlantModels.COCONUT)
        return toy

    @staticmethod
    def frond_paint(crown: Vector):
        return lambda point, normal: ToyMesh.blend(PlantModels.LEAF_DARK, PlantModels.LEAF, 0.25 + 0.55 * max(normal.z, 0) + 12 * (point - crown).length)

    @staticmethod
    def pine() -> ToyMesh:
        """A pine 54 millimeters tall with four skirts of needles that droop."""
        toy = ToyMesh()
        toy.add(BlenderModel.cylinder(0.0032, 0.016, 5, Matrix.Translation((0, 0, 0.004)), 0, 0.0024), PlantModels.TRUNK_DARK)
        for tier in range(4):
            reach, low = 0.0158 - 0.0034 * tier, 0.009 + 0.0098 * tier
            skirt = BlenderModel.lathe([(0, low + 0.004), (reach, low - 0.0012), (reach * 0.44, low + 0.0085), (0, low + 0.0165)], 12)
            for vertex in skirt.verts:
                share = math.hypot(vertex.co.x, vertex.co.y) / reach
                wave = math.cos(math.atan2(vertex.co.y, vertex.co.x) * 6 + tier * math.pi) * share**3
                vertex.co.x, vertex.co.y, vertex.co.z = vertex.co.x * (1 + 0.09 * wave), vertex.co.y * (1 + 0.09 * wave), vertex.co.z - 0.0012 * wave
            toy.add(skirt, ToyMesh.two_tone(PlantModels.PINE, PlantModels.PINE_DARK, low - 0.002, low + 0.013))
        return toy

    @staticmethod
    def flowers() -> ToyMesh:
        """Five flowers up to 17 millimeters tall over a few leaves, each with a face of petals in its own color."""
        toy = ToyMesh()
        chance = random.Random(4)
        for index, color in enumerate(PlantModels.PETALS):
            angle = math.tau * index / 5 + 0.4
            root = Vector((math.cos(angle) * 0.0062, math.sin(angle) * 0.0062, 0)) if index else Vector((0, 0, 0))
            height = 0.0165 if index == 0 else chance.uniform(0.0095, 0.0135)
            head = root * 1.25 + Vector((0, 0, height))
            toy.add_round(BlenderModel.tube([tuple(root + Vector((0, 0, -0.002))), tuple(head)], [0.00055, 0.0004], 3, 1), PlantModels.LEAF_DARK)
            PlantModels.add_bloom(toy, head, color, 0.0040, 5)
        for index in range(5):
            angle = math.tau * index / 5
            way = Vector((math.cos(angle), math.sin(angle), 0))
            points = [way * 0.0012, way * 0.005 + Vector((0, 0, 0.0036)), way * 0.0095 + Vector((0, 0, 0.0028))]
            toy.add(ToyMesh.leaf(points, [0.0016, 0.0036], 0.0005, 0.3), ToyMesh.two_tone(PlantModels.LEAF, PlantModels.LEAF_DARK, 0, 0.004))
        return toy

    @staticmethod
    def add_bloom(toy: ToyMesh, head: Vector, color: tuple, reach: float, petals: int) -> None:
        """Adds a flower that looks up: a ring of petals around a yellow heart."""
        shade = ToyMesh.blend(color, (0.55, 0.25, 0.45), 0.25)
        toy.add(PlantModels.petals(head, reach, petals, 0.34), lambda point, normal: ToyMesh.blend(shade, color, (point - head).length / reach * 0.8 + 0.3))
        toy.add_round(ToyMesh.ball(tuple(head + Vector((0, 0, reach * 0.12))), (reach * 0.34, reach * 0.34, reach * 0.28), 5, 2), PlantModels.YELLOW)

    @staticmethod
    def petals(center: Vector, reach: float, petals: int, rise: float, turn: float = 0.0) -> bmesh.types.BMesh:
        """A ring of petals in one closed sheet around a point, whose tips rise by a share of their reach."""
        part = bmesh.new()
        top, bottom = part.verts.new(center + Vector((0, 0, reach * 0.06))), part.verts.new(center - Vector((0, 0, reach * 0.06)))
        rim = []
        for petal in range(petals):
            for step, share in ((0, 0.42), (0.3, 1.0), (0.7, 1.0)):
                angle = math.tau * (petal + step) / petals + turn
                rim.append(part.verts.new(center + Vector((math.cos(angle), math.sin(angle), rise)) * reach * share))
        for index, corner in enumerate(rim):
            following = rim[(index + 1) % len(rim)]
            part.faces.new((top, corner, following))
            part.faces.new((bottom, following, corner))
        return part

    @staticmethod
    def lily() -> ToyMesh:
        """Three pads that float, each cut to its middle, with an open bloom on the largest."""
        toy = ToyMesh()
        for center, radius, turn in (((0, 0), 0.0105, 0.4), ((0.0145, 0.0075), 0.0065, 2.6), ((-0.006, 0.0152), 0.0055, 4.6)):
            pad = BlenderModel.lathe([(0, 0.0002), (radius, 0.0008), (radius * 0.9, 0.0011), (0, 0.0008)], 14)
            for vertex in pad.verts:
                angle = math.atan2(vertex.co.y, vertex.co.x)
                if abs(angle) < 0.2:
                    vertex.co.x *= 0.35
                    vertex.co.y *= 0.35
            pad.transform(Matrix.Translation((*center, 0)) @ Matrix.Rotation(turn, 4, "Z"))
            toy.add(pad, ToyMesh.two_tone(PlantModels.LEAF, PlantModels.LEAF_DARK, 0, 0.001))
        for count, rise, reach, turn in ((7, 0.45, 0.0058, 0.0), (5, 1.3, 0.0032, 0.6)):
            toy.add(PlantModels.petals(Vector((0.001, 0, 0.0018)), reach, count, rise, turn), lambda point, normal: ToyMesh.blend(PlantModels.PINK, PlantModels.CREAM, point.z * 170 - 0.25))
        toy.add_round(ToyMesh.ball((0.001, 0, 0.0034), (0.0013, 0.0013, 0.0016), 5, 3), PlantModels.YELLOW)
        return toy

    @staticmethod
    def cactus() -> ToyMesh:
        """A cactus 34 millimeters tall with two raised arms and a flower on its head."""
        toy = ToyMesh()
        body = [([(0, 0, -0.004), (0, 0, 0.004), (0, 0, 0.018), (0, 0, 0.029)], [0.0044, 0.0052, 0.0054, 0.0038])]
        body.append(([(0.003, 0, 0.012), (0.0095, 0, 0.0128), (0.0112, 0, 0.0170), (0.0112, 0, 0.0225)], [0.0026, 0.0028, 0.0029, 0.0023]))
        body.append(([(-0.003, 0, 0.0085), (-0.0088, 0, 0.0090), (-0.0102, 0, 0.0122), (-0.0102, 0, 0.0165)], [0.0023, 0.0025, 0.0026, 0.0020]))
        parts = []
        for points, radii in body:
            parts.append(BlenderModel.tube(points, radii, 12))
            parts.append(ToyMesh.ball(points[-1], radii[-1] * 1.02, 10, 8))
        skin = ToyMesh.grown(parts, 0.0008, 220, 3)
        toy.add_round(skin, PlantModels.cactus_paint)
        PlantModels.add_bloom(toy, Vector((0.0002, 0, 0.0332)), PlantModels.PINK, 0.0042, 5)
        return toy

    @staticmethod
    def cactus_paint(point: Vector, normal: Vector) -> tuple:
        rib = math.cos(math.atan2(normal.y, normal.x) * 7)
        return ToyMesh.blend(PlantModels.CACTUS_DARK, PlantModels.CACTUS, 0.35 + 0.35 * rib + 0.5 * normal.z + 10 * point.z)

    @staticmethod
    def coral() -> ToyMesh:
        """A coral 26 millimeters wide whose branches fork with round tips."""
        toy = ToyMesh()
        chance = random.Random(8)
        parts = [ToyMesh.ball((0, 0, 0), (0.0045, 0.0045, 0.0025))]
        for branch in range(6):
            angle = math.tau * branch / 6 + chance.uniform(-0.3, 0.3)
            way = Vector((math.cos(angle), math.sin(angle), 0))
            fork = way * 0.0058 + Vector((0, 0, 0.0068))
            parts.append(BlenderModel.tube([(0, 0, 0), tuple(way * 0.0032 + Vector((0, 0, 0.003))), tuple(fork)], [0.0019, 0.0017, 0.0015], 8))
            for side in (-1, 1):
                across = Vector((-way.y, way.x, 0)) * side
                tip = fork + way * 0.0036 + across * 0.0030 + Vector((0, 0, chance.uniform(0.0055, 0.0085)))
                parts.append(BlenderModel.tube([tuple(fork), tuple((fork + tip) / 2 + across * 0.0008), tuple(tip)], [0.0015, 0.0014, 0.0014], 8))
                parts.append(ToyMesh.ball(tuple(tip), 0.0018, 8, 6))
        toy.add_round(ToyMesh.grown(parts, 0.0007, 260, 3), lambda point, normal: ToyMesh.blend(PlantModels.CORAL, PlantModels.CORAL_LIGHT, point.z * 95 - 0.7))
        return toy

    @staticmethod
    def tuft() -> ToyMesh:
        """A tuft of four flat blades, 11 millimeters tall and light at the tips, whose material shows both sides. Thousands of them stand on the island, so each blade takes three triangles."""
        toy = ToyMesh()
        for blade in range(4):
            angle = math.tau * blade / 4 + 0.3
            way = Vector((math.cos(angle), math.sin(angle), 0))
            height = 0.0110 if blade % 2 else 0.0085
            points = [way * 0.0006, way * 0.0022 + Vector((0, 0, height * 0.55)), way * 0.0050 + Vector((0, 0, height))]
            toy.add(PlantModels.blade(points, Vector((-way.y, way.x, 0)), 0.0017), lambda point, normal: ToyMesh.blend(PlantModels.LEAF_DARK, PlantModels.LEAF, 0.25 + point.z * 110))
        return toy

    @staticmethod
    def blade(points: list, across: Vector, width: float) -> bmesh.types.BMesh:
        """A flat blade of grass that ends in a point."""
        part = bmesh.new()
        low, middle = ([part.verts.new(center + across * width * share * side) for side in (0.5, -0.5)] for center, share in ((points[0], 1.0), (points[1], 0.75)))
        part.faces.new((low[0], low[1], middle[1], middle[0]))
        part.faces.new((middle[0], middle[1], part.verts.new(points[2])))
        return part


if __name__ == "__main__":
    PlantModels.main()
