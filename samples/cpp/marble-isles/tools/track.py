import itertools
import math
import random

from low_poly import LowPoly
from route import Route

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape
from haylen_art.toy_parts import ToyParts
from haylen_art.vector_math import VectorMath


class Track:
    """What leads from one island to the next: bridges of planks with ropes or without them, and gutters that a marble shoots down. Each one adds what people see to a `ColorMesh` and what the marble rolls on to a plain list of triangles."""

    WOOD = ((0.80, 0.56, 0.34), (0.74, 0.50, 0.30), (0.85, 0.62, 0.39), (0.77, 0.54, 0.35))
    BEAM = (0.50, 0.33, 0.22)
    ROPE = (0.96, 0.87, 0.66)
    TRIM = (0.96, 0.45, 0.40)
    CREAM = (0.99, 0.94, 0.82)
    PLANK = 0.60

    # The radius of a gutter, and how far its walls climb to each side of its bottom, in radians.
    RADIUS = 1.15
    SWEEP = 1.35

    @staticmethod
    def frames(points: list) -> list:
        """Returns each point of a way with its direction and its right side, which stays level."""
        frames = []
        for index, point in enumerate(points):
            before, after = points[max(index - 1, 0)], points[min(index + 1, len(points) - 1)]
            ahead = VectorMath.normalize(tuple(b - a for a, b in zip(before, after, strict=True)))
            side = VectorMath.normalize((-ahead[2], 0.0, ahead[0]))
            frames.append((point, ahead, side))
        return frames

    @staticmethod
    def offset(frame: tuple, right: float, up: float) -> tuple:
        """Returns the point beside and over a place of the way."""
        point, ahead, side = frame
        over = VectorMath.cross(side, ahead)
        return tuple(point[axis] + side[axis] * right + over[axis] * up for axis in range(3))

    @staticmethod
    def ribbon(solid: list, frames: list, profile: list) -> None:
        """Adds the surface that a line across the way sweeps along it, whose points run from the left to the right as pairs of a side and a height, so it faces up."""
        rows = [[Track.offset(frame, *corner) for corner in profile] for frame in frames]
        for near, far in itertools.pairwise(rows):
            for index in range(len(profile) - 1):
                solid.append((near[index], near[index + 1], far[index + 1]))
                solid.append((near[index], far[index + 1], far[index]))

    @staticmethod
    def sweep(mesh: ColorMesh, frames: list, profile: list, paint, part: str = "paint") -> None:
        """Adds a closed profile, a loop of corners that each come with the way they face, swept along the way with both of its ends closed. The function `paint(along, corner)` colors the corner of a step."""
        lists = mesh.lists(part)
        first = len(lists["positions"])
        count = len(profile)
        for step, frame in enumerate(frames):
            _, ahead, side = frame
            over = VectorMath.cross(side, ahead)
            for corner, (right, up, out_right, out_up) in enumerate(profile):
                normal = VectorMath.normalize(tuple(side[axis] * out_right + over[axis] * out_up for axis in range(3)))
                mesh.vertex(lists, Track.offset(frame, right, up), normal, lambda _position, _normal, step=step, corner=corner: paint(step, corner))
        for step in range(len(frames) - 1):
            for corner in range(count):
                near, far = first + step * count, first + (step + 1) * count
                following = (corner + 1) % count
                Track.face(lists, (near + corner, near + following, far + following))
                Track.face(lists, (near + corner, far + following, far + corner))

        # The ends close between each corner and the one across the loop.
        for step, facing in ((0, -1.0), (len(frames) - 1, 1.0)):
            normal = tuple(facing * value for value in frames[step][1])
            base = len(lists["positions"])
            for corner, (right, up, _, _) in enumerate(profile):
                mesh.vertex(lists, Track.offset(frames[step], right, up), normal, lambda _position, _normal, step=step, corner=corner: paint(step, corner))
            for corner in range(count // 2 - 1):
                Track.face(lists, (base + corner, base + corner + 1, base + count - 2 - corner))
                Track.face(lists, (base + corner, base + count - 2 - corner, base + count - 1 - corner))

    @staticmethod
    def face(lists: dict, corners: tuple) -> None:
        """Adds a triangle whose front looks the way that its normals do."""
        p0, p1, p2 = (lists["positions"][corner] for corner in corners)
        cross = VectorMath.cross(ColorMesh.subtract(p1, p0), ColorMesh.subtract(p2, p0))
        agrees = VectorMath.dot(cross, lists["normals"][corners[0]]) + VectorMath.dot(cross, lists["normals"][corners[2]]) > 0
        ColorMesh.triangle(lists, corners if agrees else (corners[0], corners[2], corners[1]))

    @staticmethod
    def pipe(mesh: ColorMesh, frames: list, right: float, up: float, radius: float, color: tuple, sides: int) -> None:
        """Adds a bar of a few sides that follows the way beside and over it and shades as a round one."""
        turns = [math.tau * (index + 0.5) / sides for index in range(sides)]
        loop = [(right + radius * math.cos(turn), up + radius * math.sin(turn), math.cos(turn), math.sin(turn)) for turn in turns]
        Track.sweep(mesh, frames, loop, lambda _step, _corner: color)

    @staticmethod
    def bridge(mesh: ColorMesh, solid: list, points: list, width: float, rails: bool, seed: int) -> None:
        """Adds a bridge of planks. One with rails has posts with ropes, which hold the marble, and one without them shows the beams that carry it."""
        route = Route(points)
        chance = random.Random(seed)
        count = max(2, round(route.length() / Track.PLANK))
        for index in range(count):
            along = route.length() * (index + 0.5) / count
            near, far = route.point(max(along - 0.25, 0.0)), route.point(min(along + 0.25, route.length()))
            slope = math.atan2(far[1] - near[1], math.hypot(far[0] - near[0], far[2] - near[2]))
            board = ToyParts.pitch(LowPoly.box((width + chance.uniform(-0.05, 0.10), 0.14, route.length() / count - 0.05)), slope)
            place = route.point(along)
            board = MeshShape.place(board, (place[0], place[1] - 0.07, place[2]), yaw=route.yaw(along) + chance.uniform(-0.012, 0.012))
            mesh.add(board, ColorMesh.plain(chance.choice(Track.WOOD)))

        frames = Track.frames(route.points)
        half = width / 2
        Track.ribbon(solid, frames, [(-half, -0.2), (-half, 0.0), (half, 0.0), (half, -0.2)])
        if rails:
            Track.rails(mesh, solid, route, half)
            return
        for side in (-1, 1):
            Track.pipe(mesh, Track.thin(frames, 2.4), side * (half - 0.28), -0.23, 0.12, Track.BEAM, 4)

    @staticmethod
    def rails(mesh: ColorMesh, solid: list, route: Route, half: float) -> None:
        """Adds posts with round heads and the ropes that hang between them, and an even wall in their place for the marble."""
        spans = max(1, round(route.length() / 3.2))
        for side in (-1, 1):
            heads = [route.beside(route.length() * index / spans, side * half) for index in range(spans + 1)]
            for foot in heads:
                LowPoly.post(mesh, (foot[0], foot[1] - 0.25, foot[2]), (foot[0], foot[1] + 0.74, foot[2]), (0.11, 0.09), Track.BEAM, 4)
                LowPoly.lump(mesh, (foot[0], foot[1] + 0.84, foot[2]), (0.15, 0.15, 0.15), ColorMesh.plain(Track.TRIM), 3, 5)
            for near, far in itertools.pairwise(heads):
                middle = Route.mix(near, far, 0.5)
                for height in (0.62, 0.32):
                    low = (middle[0], middle[1] + height - 0.12, middle[2])
                    LowPoly.post(mesh, (near[0], near[1] + height, near[2]), low, (0.035, 0.035), Track.ROPE, 3)
                    LowPoly.post(mesh, low, (far[0], far[1] + height, far[2]), (0.035, 0.035), Track.ROPE, 3)
            wall = [(side * (half - 0.02), -0.1), (side * (half - 0.02), 1.1)]
            Track.ribbon(solid, Track.frames(route.points), wall if side > 0 else wall[::-1])

    @staticmethod
    def thin(frames: list, step: float) -> list:
        """Returns the frames of a way about so many meters apart, with its first and its last one."""
        count = max(1, round((len(frames) - 1) * Route.STEP / step))
        return [frames[round((len(frames) - 1) * index / count)] for index in range(count + 1)]

    @staticmethod
    def gutter(mesh: ColorMesh, solid: list, points: list) -> None:
        """Adds a gutter of staves, half a pipe that holds a marble at any speed. The marble rolls on a finer surface than the one that shows."""
        frames = Track.frames(Route(points).points)
        shown = Track.thin(frames, 1.45)
        thick, steps = 0.11, 6
        inner, outer = Track.arc(steps, 0.0, -1.0), Track.arc(steps, thick, 1.0)
        Track.sweep(mesh, shown, [*inner, *outer[::-1]], lambda _step, corner: Track.stave(corner, steps))
        for side in (-1, 1):
            reach = Track.RADIUS + thick / 2
            Track.pipe(mesh, shown, side * reach * math.sin(Track.SWEEP), Track.RADIUS - reach * math.cos(Track.SWEEP), 0.11, Track.TRIM, 4)
        Track.ribbon(solid, [*frames[:-1:2], frames[-1]], [(right, up) for right, up, _, _ in Track.arc(14, 0.0, -1.0)])

    @staticmethod
    def arc(steps: int, thick: float, facing: float) -> list:
        """Returns the corners across a gutter from its left rim to its right one, each with the way it faces."""
        corners = []
        for step in range(steps + 1):
            turn = Track.SWEEP * (2 * step / steps - 1)
            right, up = math.sin(turn), -math.cos(turn)
            corners.append(((Track.RADIUS + thick) * right, Track.RADIUS + (Track.RADIUS + thick) * up, facing * right, facing * up))
        return corners

    @staticmethod
    def stave(corner: int, last: int) -> tuple:
        """Returns the color of a corner of a gutter: staves inside between two rims."""
        if corner > last:
            return Track.BEAM
        if corner in (0, last):
            return Track.TRIM
        return Track.WOOD[corner % 4]
