import functools
import math
from collections.abc import Callable

from haylen_art.mesh_shape import MeshShape
from haylen_art.vector_math import VectorMath


class ToyParts:
    """The parts of the toy models of the samples, chunky and rounded, in meters with `y` up: each one is a mesh of `MeshShape`, or a table of meshes by the material that they take."""

    @staticmethod
    def lathe(profile: list, segments: int = 24) -> dict:
        """Returns a profile, pairs of a radius and a height from the bottom to the top, turned around `y`. It is smooth along the profile, and a pair that comes twice makes a hard edge."""
        mesh = MeshShape.empty()
        slopes = []
        for index, point in enumerate(profile):
            before = profile[index - 1] if index > 0 and profile[index - 1] != point else None
            after = profile[index + 1] if index + 1 < len(profile) and profile[index + 1] != point else None
            sides = [ToyParts.out(first, second) for first, second in ((before, point), (point, after)) if first and second]
            slopes.append(VectorMath.normalize((sum(side[0] for side in sides), sum(side[1] for side in sides), 0.0)))
        for column in range(segments + 1):
            angle = math.tau * column / segments
            for (radius, height), slope in zip(profile, slopes, strict=True):
                mesh["positions"].append((radius * math.cos(angle), height, -radius * math.sin(angle)))
                mesh["normals"].append((slope[0] * math.cos(angle), slope[1], -slope[0] * math.sin(angle)))
                mesh["uvs"].append((column / segments, 1 - height))
        rows = len(profile)
        for column in range(segments):
            for row in range(rows - 1):
                if profile[row] == profile[row + 1]:
                    continue
                low, high = column * rows + row, column * rows + row + 1
                if profile[row][0] > 0:
                    mesh["indices"].extend((low, low + rows, high + rows if profile[row + 1][0] > 0 else high))
                if profile[row + 1][0] > 0:
                    mesh["indices"].extend((low, high + rows, high))
        return mesh

    @staticmethod
    def out(first: tuple, second: tuple) -> tuple:
        """Returns the direction out of a piece of a profile."""
        across, up = second[0] - first[0], second[1] - first[1]
        length = math.hypot(across, up)
        return (up / length, -across / length)

    @staticmethod
    def pitch(mesh: dict, angle: float) -> dict:
        """Returns the mesh turned around the `x` axis."""
        cosine, sine = math.cos(angle), math.sin(angle)
        result = {"uvs": list(mesh["uvs"]), "indices": list(mesh["indices"])}
        for key in ("positions", "normals"):
            result[key] = [(x, y * cosine - z * sine, y * sine + z * cosine) for x, y, z in mesh[key]]
        return result

    @staticmethod
    def block(size: tuple, middle: tuple, radius: float = 0.02, yaw: float = 0.0) -> dict:
        """Returns a box with soft edges around a point."""
        return MeshShape.place(MeshShape.rounded_box(size, min(radius, min(size) * 0.45), 2), middle, yaw=yaw)

    @staticmethod
    def rod(start: tuple, end: tuple, radius: float, segments: int = 10) -> dict:
        """Returns a round bar from one point to another."""
        way = tuple(b - a for a, b in zip(start, end, strict=True))
        length = math.sqrt(VectorMath.dot(way, way))
        flat = math.hypot(way[0], way[2])
        bar = ToyParts.pitch(MeshShape.cylinder(radius, length, segments), math.atan2(flat, way[1]))
        return MeshShape.place(bar, start, yaw=math.atan2(way[0], way[2]))

    @staticmethod
    def lump(places: list) -> dict:
        """Returns balls that grow into each other, each a point and a radius, such as a bush or a fleece."""
        return MeshShape.merge(*[MeshShape.place(MeshShape.sphere(radius, 10, 16), middle) for middle, radius in places])

    @staticmethod
    def meadow(radius: float) -> dict:
        """Returns a round patch of ground 10 centimeters thick with a soft edge."""
        return ToyParts.lathe([(0.0, 0.0), (radius - 0.04, 0.0), (radius, 0.03), (radius, 0.06), (radius - 0.05, 0.1), (0.0, 0.1)], 48)

    @staticmethod
    def window(width: float, height: float, middle: tuple) -> dict:
        """Returns a window that faces along `z`: a frame with a cross and a sill, and the glass behind them."""
        x, y, z = middle
        bar = 0.035
        frame = [
            ToyParts.block((width + 0.08, 0.05, 0.07), (x, y + height / 2 + 0.015, z)),
            ToyParts.block((width + 0.14, 0.05, 0.12), (x, y - height / 2 - 0.02, z + 0.02)),
            *[ToyParts.block((0.05, height, 0.07), (x + side * (width / 2 + 0.015), y, z)) for side in (-1, 1)],
            ToyParts.block((bar, height, 0.05), (x, y, z), 0.01),
            ToyParts.block((width, bar, 0.05), (x, y, z), 0.01),
        ]
        return {"frame": MeshShape.merge(*frame), "glass": MeshShape.place(MeshShape.box((width, height, 0.03)), (x, y, z - 0.005))}

    @staticmethod
    def door(width: float, height: float, middle: tuple) -> dict:
        """Returns a door that faces along `z` and stands on its middle at the bottom: planks in a frame, with a knob."""
        x, y, z = middle
        plank = width / 4
        planks = [ToyParts.block((plank - 0.008, height, 0.05), (x - width / 2 + plank * (index + 0.5), y + height / 2, z), 0.012) for index in range(4)]
        frame = [
            *[ToyParts.block((0.06, height + 0.05, 0.09), (x + side * (width / 2 + 0.03), y + height / 2 + 0.02, z)) for side in (-1, 1)],
            ToyParts.block((width + 0.16, 0.07, 0.1), (x, y + height + 0.04, z)),
        ]
        return {"leaf": MeshShape.merge(*planks), "frame": MeshShape.merge(*frame), "knob": MeshShape.place(MeshShape.sphere(0.028, 8, 12), (x + width * 0.34, y + height * 0.48, z + 0.045))}

    @staticmethod
    def gable_trim(width: float, height: float, depth: float, base: float) -> dict:
        """Returns the boards along both gables of a roof of `MeshShape.prism` that stands at a height, with its ridge."""
        slope = math.atan2(height, depth / 2)
        length = math.hypot(height, depth / 2)
        parts = [ToyParts.rod((-width / 2 - 0.03, base + height + 0.005, 0), (width / 2 + 0.03, base + height + 0.005, 0), 0.05, 12)]
        for end in (-1, 1):
            for side in (-1, 1):
                board = ToyParts.pitch(MeshShape.rounded_box((0.07, 0.09, length + 0.05), 0.02, 2), side * slope)
                parts.append(MeshShape.place(board, (end * (width / 2 + 0.01), base + height / 2 + 0.01, side * depth / 4)))
        return MeshShape.merge(*parts)

    @staticmethod
    def chimney(place: tuple, height: float) -> dict:
        """Returns a chimney that stands at a point, with a wider crown and a pot."""
        x, y, z = place
        return MeshShape.merge(
            ToyParts.block((0.22, height, 0.22), (x, y + height / 2, z), 0.02),
            ToyParts.block((0.29, 0.07, 0.29), (x, y + height, z), 0.02),
            MeshShape.place(ToyParts.lathe([(0.0, 0.0), (0.075, 0.0), (0.06, 0.12), (0.06, 0.12), (0.0, 0.12)], 14), (x, y + height + 0.03, z)),
        )

    @staticmethod
    def pine(height: float) -> dict:
        """Returns the four skirts of a pine of a height, whose edges droop, over the room for its trunk."""
        tiers = []
        for tier in range(4):
            reach = height * (0.24 - 0.045 * tier)
            low, rise = height * (0.2 + 0.18 * tier), height * 0.3
            skirt = [
                (0.0, low + rise * 0.18),
                (reach * 0.72, low + rise * 0.05),
                (reach, low - rise * 0.05),
                (reach, low + rise * 0.02),
                (reach * 0.5, low + rise * 0.42),
                (reach * 0.16, low + rise * 0.86),
                (0.0, low + rise),
            ]
            mesh = ToyParts.lathe(skirt, 20)
            mesh["positions"] = [ToyParts.fringe(point, reach, tier) for point in mesh["positions"]]
            tiers.append(mesh)
        return MeshShape.merge(*tiers)

    @staticmethod
    def fringe(point: tuple, reach: float, tier: int) -> tuple:
        """Moves the edge of a skirt in and out, so it reads as branches."""
        x, y, z = point
        share = math.hypot(x, z) / reach
        wave = 1 + 0.09 * share**3 * math.cos(math.atan2(z, x) * 7 + tier * 1.3)
        return (x * wave, y - 0.05 * reach * share**3 * math.cos(math.atan2(z, x) * 7 + tier * 1.3), z * wave)

    @staticmethod
    def lattice(length: float, height: float, width: float, bays: int, taper: float = 1.0) -> dict:
        """Returns a truss along `x` from the origin: four chords, which close in by `taper` at the far end, with crossing braces between them."""
        corner = functools.partial(ToyParts.truss_corner, length, height, width, taper)
        return MeshShape.merge(*[ToyParts.rod(*ends, thick, 8) for ends, thick in ToyParts.truss(corner, bays)])

    @staticmethod
    def truss_corner(length: float, height: float, width: float, taper: float, share: float, up: int, side: int) -> tuple:
        """Returns the corner of a truss at the share of its length, above or below its axis by the sign of `up` and on a side by the sign of `side`."""
        scale = 1 + (taper - 1) * share
        return (length * share, up * height / 2 * scale, side * width / 2 * scale)

    @staticmethod
    def truss(corner: Callable[[float, int, int], tuple], bays: int) -> list:
        """Returns the ends and the radius of every bar of a truss, whose corners the function `corner` places."""
        bars = [((corner(0.0, up, side), corner(1.0, up, side)), 0.024) for up in (-1, 1) for side in (-1, 1)]
        for bay in range(bays):
            first, second = bay / bays, (bay + 1) / bays
            flip = 1 if bay % 2 else -1
            bars.extend(((corner(first, -flip, side), corner(second, flip, side)), 0.013) for side in (-1, 1))
            bars.extend(((corner(first, up, -flip), corner(second, up, flip)), 0.013) for up in (-1, 1))
        for bay in range(bays + 1):
            share = bay / bays
            bars.extend(((corner(share, -1, side), corner(share, 1, side)), 0.015) for side in (-1, 1))
            bars.extend(((corner(share, up, -1), corner(share, up, 1)), 0.015) for up in (-1, 1))
        return bars
