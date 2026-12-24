"""Writes the cars of the city, one file for each, into `content/models/cars/`: the van of the mechanic, the compact and the truck of the traffic.

A car stands on `y` 0 and faces along negative `z`, as the vehicles of the physics do. Its wheels are nodes of their own, `wheel1` to `wheel4` in the order front left, front right, rear left and rear right, so the game moves each one where the suspension holds it. The bodywork of the compact and of the truck is white in the material `body`, which the game tints for each car. Run it from the repository with `uv run samples/games/bolt-city/tools/write-cars.py`. The same run always writes the same files.
"""

import math
from itertools import pairwise
from pathlib import Path
from typing import ClassVar

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape


class CarModels:
    """Builds and writes the cars of the city."""

    FOLDER = Path(__file__).resolve().parents[1] / "content" / "models" / "cars"

    # The colors in sRGB, from the palette of the style guide of the game.
    YELLOW = (1.0, 0.76, 0.22)
    TEAL = (0.13, 0.55, 0.60)
    WHITE = (0.97, 0.97, 0.98)
    CREAM = (0.99, 0.92, 0.77)
    GLASS = (0.16, 0.24, 0.36)
    IRON = (0.25, 0.27, 0.40)
    RUBBER = (0.14, 0.14, 0.21)
    STEEL = (0.80, 0.82, 0.88)
    WOOD = (0.76, 0.53, 0.33)
    LAMP = (1.0, 0.97, 0.88)
    TAIL = (0.95, 0.22, 0.20)

    # The places of the wheels of each car, half the track, half the wheelbase and where its middle lies, with their radius and width.
    WHEELS: ClassVar[dict[str, dict]] = {
        "van": {"track": 0.84, "base": 1.30, "middle": -0.05, "radius": 0.36, "width": 0.26},
        "compact": {"track": 0.71, "base": 1.02, "middle": 0.0, "radius": 0.31, "width": 0.22},
        "truck": {"track": 0.92, "base": 1.95, "middle": 0.05, "radius": 0.46, "width": 0.32},
    }

    @staticmethod
    def section(half: float, bottom: float, top: float, z: float, v: float, square: float) -> tuple:
        """Returns a point around a rounded section of a body, whose corners get sharper as `square` grows."""
        angle = 2.0 * math.pi * v
        across, up = math.sin(angle), math.cos(angle)
        x = math.copysign(abs(across) ** (2.0 / square), across)
        y = math.copysign(abs(up) ** (2.0 / square), up)
        return (x * half, (top + bottom) / 2 + y * (top - bottom) / 2, z)

    @staticmethod
    def loft(mesh: ColorMesh, stations: list, paint, square: float = 6.0, part: str = "paint", segments: int = 56, car: str | None = None) -> None:
        """Adds a closed body through its stations from the front to the back, each a place along `z`, half its width, its bottom and its top, with smooth steps between them and round ends. The bodywork of a `car` opens an arch over each of its wheels."""
        path = CarModels.rounded(CarModels.arched(stations, car) if car else stations, 1 if car else 3)
        mesh.surface(len(path) - 1, segments, lambda u, v: CarModels.section(*path[round(u * (len(path) - 1))], v, square), paint, part=part)

    @staticmethod
    def rounded(stations: list, count: int) -> list:
        """Returns the sections of a body, each half its width, its bottom, its top and its place: the stations joined by `count` steps each, and both ends closed over a small round."""
        steps = []
        for first, second in pairwise(stations):
            steps.extend(
                tuple(a + (b - a) * ColorMesh.smooth(0.0, 1.0, share / count) if index else a + (b - a) * share / count for index, (a, b) in enumerate(zip(first, second, strict=True)))
                for share in range(count)
            )
        steps.append(stations[-1])
        path = []
        for (z, half, bottom, top), side in ((steps[0], -1.0), (steps[-1], 1.0)):
            end = []
            middle, size = (bottom + top) / 2, min(half, (top - bottom) / 2)
            edge = min(0.10, size * 0.4)
            for turn in (None, 1.0, 0.5, 0.15):
                share = 0.0 if turn is None else (size - edge * turn) / size
                depth = 0.05 * (1.0 - (turn or 1.0) ** 2) - 0.05
                end.append((half * share, middle + (bottom - middle) * share, middle + (top - middle) * share, z - side * depth))
            path.append(end)
        body = [(half, bottom, top, z) for z, half, bottom, top in steps]
        return [*path[0], *body, *reversed(path[1])]

    @staticmethod
    def block(mesh: ColorMesh, size: tuple, place: tuple, color: tuple, radius: float = 0.03, part: str = "paint") -> None:
        mesh.add(MeshShape.rounded_box(size, radius, 3), ColorMesh.plain(color), place, part=part)

    @staticmethod
    def wheel(radius: float, width: float) -> ColorMesh:
        """A tire with a light hub, around its own middle with its axle along `x`."""
        mesh = ColorMesh()
        profile = [
            (-0.42, 0.0),
            (-0.42, 0.50),
            (-0.36, 0.58),
            (-0.46, 0.66),
            (-0.50, 0.78),
            (-0.44, 0.94),
            (-0.24, 1.0),
            (0.24, 1.0),
            (0.44, 0.94),
            (0.50, 0.78),
            (0.46, 0.66),
            (0.36, 0.58),
            (0.42, 0.50),
            (0.42, 0.0),
        ]
        turned = [(height * width, reach * radius) for height, reach in profile]
        mesh.revolve(
            turned,
            lambda position, normal: CarModels.STEEL if math.hypot(position[1], position[2]) < radius * 0.60 else CarModels.RUBBER,
            segments=32,
            shape=lambda point: (point[1], point[0], point[2]),
        )
        for step in range(5):
            angle = 2 * math.pi * step / 5
            for side in (-0.42, 0.42):
                mesh.ellipsoid((side * width, radius * 0.32 * math.sin(angle), radius * 0.32 * math.cos(angle)), (0.012, 0.035, 0.035), ColorMesh.plain(CarModels.IRON), rings=6, segments=10)
        return mesh

    @staticmethod
    def places(name: str) -> list:
        """Returns the places of the middles of the wheels, in the order of the vehicle."""
        spot = CarModels.WHEELS[name]
        return [(side * spot["track"], spot["radius"], spot["middle"] + row * spot["base"]) for row in (-1.0, 1.0) for side in (-1.0, 1.0)]

    @staticmethod
    def arched(stations: list, name: str) -> list:
        """Returns the stations of a bodywork close to each other, whose bottom rises in a round arch over the wheels of the car."""
        spot = CarModels.WHEELS[name]
        reach = spot["radius"] + 0.07
        axles = [spot["middle"] + row * spot["base"] for row in (-1.0, 1.0)]
        places = {round(stations[0][0] + (stations[-1][0] - stations[0][0]) * step / 40, 4) for step in range(41)}
        for axle in axles:
            places |= {round(axle - reach * math.cos(math.pi * step / 14), 4) for step in range(15)}
            places |= {round(axle + side * (reach + 0.02), 4) for side in (-1.0, 1.0)}
        result = []
        for place in sorted(place for place in places if stations[0][0] <= place <= stations[-1][0]):
            half, bottom, top = CarModels.between(stations, place)
            for axle in axles:
                if abs(place - axle) < reach:
                    bottom = max(bottom, spot["radius"] + math.sqrt(reach * reach - (place - axle) ** 2))
            result.append((place, half, bottom, top))
        return result

    @staticmethod
    def between(stations: list, place: float) -> tuple:
        """Returns half the width, the bottom and the top of a body at a place along it."""
        for (start, *first), (end, *second) in pairwise(stations):
            if place <= end:
                share = ColorMesh.smooth(start, end, place)
                return tuple(a + (b - a) * share for a, b in zip(first, second, strict=True))
        return stations[-1][1:]

    @staticmethod
    def floor(mesh: ColorMesh, name: str, length: float, top: float) -> None:
        """Adds the dark underside between the wheels, which fills the arches from inside."""
        spot = CarModels.WHEELS[name]
        width = 2 * (spot["track"] - spot["width"] / 2 - 0.05)
        CarModels.block(mesh, (width, top - 0.26, length), (0.0, (top + 0.26) / 2, spot["middle"]), CarModels.RUBBER, 0.04)

    @staticmethod
    def lights(mesh: ColorMesh, front: tuple, rear: tuple, size: float) -> None:
        """Adds round lamps in front and tall lamps at the back, from the place of the one at the right side."""
        for side in (-1.0, 1.0):
            mesh.ellipsoid((side * front[0], front[1], front[2]), (size * 1.28, size * 1.28, 0.05), ColorMesh.plain(CarModels.IRON), rings=10, segments=22)
            mesh.ellipsoid((side * front[0], front[1], front[2] - 0.025), (size, size, 0.05), ColorMesh.plain(CarModels.LAMP), rings=10, segments=22, part="lamp")
            mesh.add(MeshShape.rounded_box((size * 1.1, size * 2.0, 0.06), 0.025, 3), ColorMesh.plain(CarModels.TAIL), (side * rear[0], rear[1], rear[2]), part="tail")

    @staticmethod
    def bumpers(mesh: ColorMesh, width: float, front: float, rear: float, height: float) -> None:
        for z in (front, rear):
            CarModels.block(mesh, (width, 0.17, 0.16), (0.0, height, z), CarModels.IRON, 0.07)
        CarModels.block(mesh, (0.40, 0.11, 0.02), (0.0, height + 0.01, front - 0.082), CarModels.CREAM, 0.008)
        CarModels.block(mesh, (0.40, 0.11, 0.02), (0.0, height + 0.01, rear + 0.082), CarModels.CREAM, 0.008)

    @staticmethod
    def van() -> ColorMesh:
        """The van of the mechanic, 4.2 meters long, in the yellow of the player with a teal stripe, a ladder and a lamp on its roof."""
        mesh = ColorMesh()
        body = [(-2.02, 0.84, 0.28, 0.98), (-1.75, 0.92, 0.24, 1.10), (-1.30, 0.94, 0.24, 1.20), (-0.98, 0.94, 0.24, 1.28), (0.0, 0.94, 0.24, 1.30), (1.80, 0.94, 0.24, 1.30), (2.02, 0.92, 0.28, 1.28)]
        CarModels.loft(mesh, body, ColorMesh.plain(CarModels.YELLOW), 7.0, "gloss", 56, "van")
        CarModels.loft(mesh, [(-1.34, 0.70, 1.10, 1.26), (-1.05, 0.80, 1.10, 1.66), (-0.70, 0.85, 1.10, 1.96), (-0.28, 0.86, 1.10, 1.99)], ColorMesh.plain(CarModels.GLASS), 6.0, "glass")
        CarModels.loft(mesh, [(-0.42, 0.885, 1.10, 2.04), (0.0, 0.905, 1.10, 2.07), (1.80, 0.905, 1.10, 2.07), (2.00, 0.885, 1.10, 2.03)], ColorMesh.plain(CarModels.YELLOW), 7.0, "gloss")
        CarModels.loft(mesh, [(-0.84, 0.80, 1.96, 2.05), (-0.30, 0.86, 1.98, 2.09), (0.1, 0.86, 1.99, 2.09)], ColorMesh.plain(CarModels.YELLOW), 4.0, "gloss")
        CarModels.floor(mesh, "van", 3.7, 1.0)
        CarModels.lights(mesh, (0.60, 0.74, -2.06), (0.72, 1.00, 2.05), 0.12)
        CarModels.bumpers(mesh, 1.72, -2.08, 2.08, 0.40)
        for x in (-0.36, 0.36):
            mesh.limb((x, 2.20, 0.15), (x, 2.20, 1.75), (0.032, 0.032), ColorMesh.plain(CarModels.WOOD))
            for z in (0.35, 1.55):
                CarModels.block(mesh, (0.06, 0.16, 0.06), (x, 2.12, z), CarModels.IRON, 0.015)
        for step in range(6):
            place = 0.30 + 0.26 * step
            mesh.limb((-0.36, 2.20, place), (0.36, 2.20, place), (0.022, 0.022), ColorMesh.plain(CarModels.WOOD), rings=12, segments=10)
        mesh.revolve([(2.07, 0.0), (2.075, 0.13), (2.12, 0.13), (2.13, 0.10), (2.13, 0.0)], ColorMesh.plain(CarModels.IRON), segments=20, shape=lambda point: (point[0], point[1], point[2] - 0.22))
        mesh.ellipsoid((0.0, 2.15, -0.22), (0.085, 0.10, 0.085), ColorMesh.plain(CarModels.YELLOW), part="glow")
        for side in (-1.0, 1.0):
            CarModels.block(mesh, (0.03, 0.12, 3.30), (side * 0.934, 0.95, 0.06), CarModels.TEAL, 0.012, "gloss")
            CarModels.bolt(mesh, side, 0.918, 1.70, 0.85)
            CarModels.mirror(mesh, side, (0.98, 1.24, -0.98))
            CarModels.block(mesh, (0.03, 0.045, 0.17), (side * 0.945, 1.06, -0.42), CarModels.IRON, 0.012)
        return mesh

    @staticmethod
    def bolt(mesh: ColorMesh, side: float, x: float, y: float, z: float) -> None:
        """Adds the sign of the workshop on a side of the van: a teal nut with its hole."""
        outer = [(0.0, 0.0), (0.012, 0.21), (0.026, 0.20), (0.026, 0.0)]
        inner = [(0.020, 0.0), (0.024, 0.10), (0.034, 0.095), (0.034, 0.0)]
        for profile, color, segments in ((outer, CarModels.TEAL, 6), (inner, CarModels.CREAM, 20)):
            mesh.revolve(profile, ColorMesh.plain(color), segments=segments, shape=lambda point: (side * (x - 0.01 + point[1]), y + point[0], z + point[2]))

    @staticmethod
    def mirror(mesh: ColorMesh, side: float, place: tuple) -> None:
        mesh.limb((side * (place[0] - 0.12), place[1] - 0.05, place[2]), (side * (place[0] + 0.03), place[1], place[2]), (0.022, 0.022), ColorMesh.plain(CarModels.IRON), rings=12, segments=10)
        CarModels.block(mesh, (0.13, 0.20, 0.07), (side * (place[0] + 0.07), place[1] + 0.05, place[2]), CarModels.IRON, 0.03)

    @staticmethod
    def compact() -> ColorMesh:
        """A small round car, 3.2 meters long."""
        mesh = ColorMesh()
        body = [(-1.52, 0.66, 0.26, 0.74), (-1.25, 0.77, 0.22, 0.86), (-0.75, 0.80, 0.21, 0.94), (0.0, 0.81, 0.21, 0.96), (0.90, 0.80, 0.21, 0.96), (1.35, 0.76, 0.22, 0.92), (1.54, 0.66, 0.28, 0.80)]
        CarModels.loft(mesh, body, ColorMesh.plain(CarModels.WHITE), 5.0, "body", 56, "compact")
        CarModels.loft(
            mesh,
            [(-0.92, 0.56, 0.80, 0.94), (-0.55, 0.65, 0.80, 1.30), (-0.20, 0.68, 0.80, 1.43), (0.70, 0.68, 0.80, 1.43), (1.05, 0.62, 0.80, 1.24), (1.25, 0.55, 0.80, 0.94)],
            ColorMesh.plain(CarModels.GLASS),
            5.0,
            "glass",
        )
        CarModels.loft(mesh, [(-0.42, 0.58, 1.37, 1.44), (-0.10, 0.67, 1.39, 1.49), (0.60, 0.67, 1.39, 1.49), (0.88, 0.58, 1.35, 1.42)], ColorMesh.plain(CarModels.WHITE), 3.5, "body")
        for side in (-1.0, 1.0):
            CarModels.block(mesh, (0.05, 0.52, 0.12), (side * 0.672, 1.15, 0.22), CarModels.WHITE, 0.02, "body")
            CarModels.mirror(mesh, side, (0.80, 0.94, -0.62))
            CarModels.block(mesh, (0.03, 0.04, 0.15), (side * 0.812, 0.80, 0.05), CarModels.IRON, 0.012)
        CarModels.floor(mesh, "compact", 2.8, 0.78)
        CarModels.lights(mesh, (0.46, 0.62, -1.54), (0.52, 0.68, 1.56), 0.115)
        CarModels.bumpers(mesh, 1.36, -1.56, 1.58, 0.36)
        return mesh

    @staticmethod
    def truck() -> ColorMesh:
        """A truck with a box for goods, 6 meters long."""
        mesh = ColorMesh()
        CarModels.block(mesh, (0.90, 0.22, 5.4), (0.0, 0.56, 0.20), CarModels.IRON, 0.05)
        CarModels.loft(mesh, [(-2.98, 0.96, 0.36, 1.22), (-2.75, 1.03, 0.34, 1.32), (-1.55, 1.04, 0.34, 1.38), (-1.42, 1.02, 0.36, 1.36)], ColorMesh.plain(CarModels.WHITE), 7.0, "body", 56, "truck")
        CarModels.loft(mesh, [(-2.88, 0.90, 1.15, 1.40), (-2.70, 0.94, 1.15, 1.92), (-2.45, 0.96, 1.15, 2.14), (-1.62, 0.96, 1.15, 2.14)], ColorMesh.plain(CarModels.GLASS), 7.0, "glass")
        CarModels.loft(mesh, [(-2.55, 0.92, 2.08, 2.20), (-2.30, 0.99, 2.09, 2.26), (-1.60, 0.99, 2.09, 2.26), (-1.45, 0.95, 2.09, 2.22)], ColorMesh.plain(CarModels.WHITE), 5.0, "body")
        CarModels.block(mesh, (1.98, 1.04, 0.26), (0.0, 1.66, -1.56), CarModels.WHITE, 0.06, "body")
        CarModels.block(mesh, (2.16, 1.88, 4.20), (0.0, 1.72, 0.90), CarModels.CREAM, 0.09)
        for height in (0.88, 2.56):
            CarModels.block(mesh, (2.21, 0.13, 4.24), (0.0, height, 0.90), CarModels.WHITE, 0.045, "body")
        for side in (-1.0, 1.0):
            CarModels.block(mesh, (0.95, 1.50, 0.04), (side * 0.50, 1.72, 3.00), CarModels.STEEL, 0.02)
            CarModels.block(mesh, (0.05, 0.40, 0.05), (side * 0.10, 1.60, 3.04), CarModels.IRON, 0.018)
            CarModels.mirror(mesh, side, (1.08, 1.55, -2.52))
            CarModels.block(mesh, (0.03, 0.05, 0.18), (side * 1.045, 1.16, -1.82), CarModels.IRON, 0.012)
        CarModels.lights(mesh, (0.70, 0.86, -3.02), (0.86, 0.74, 2.98), 0.14)
        CarModels.bumpers(mesh, 1.94, -3.04, 2.98, 0.48)
        return mesh

    @staticmethod
    def write(name: str, body: ColorMesh) -> None:
        spot = CarModels.WHEELS[name]
        wheel = CarModels.wheel(spot["radius"], spot["width"])
        wheels = tuple((f"wheel{index}", place, wheel) for index, place in enumerate(CarModels.places(name), 1))
        data = body.glb(name.capitalize(), wheels)
        (CarModels.FOLDER / f"{name}.glb").write_bytes(data)
        print(f"Wrote `{name}.glb` with {len(data)} bytes.")

    @staticmethod
    def main() -> None:
        CarModels.write("van", CarModels.van())
        CarModels.write("compact", CarModels.compact())
        CarModels.write("truck", CarModels.truck())


if __name__ == "__main__":
    CarModels.main()
