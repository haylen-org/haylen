import itertools
import math


class Route:
    """The way of the marble through a course: a smooth curve through the points of the plan, cut into steps of a quarter of a meter, which paints the path on the islands, places the coins and turns the camera."""

    STEP = 0.25

    def __init__(self, points: list) -> None:
        self.points = list(points)
        self.lengths = [0.0]
        for before, after in itertools.pairwise(self.points):
            self.lengths.append(self.lengths[-1] + math.dist(before, after))

    @staticmethod
    def through(points: list) -> Route:
        """Returns the smooth way through the few points of a plan."""
        return Route(Route.smooth(points))

    @staticmethod
    def smooth(points: list) -> list:
        """Returns a curve through the points in steps of about the same length."""
        ends = [tuple(2 * a - b for a, b in zip(points[0], points[1], strict=True)), *points, tuple(2 * a - b for a, b in zip(points[-1], points[-2], strict=True))]
        curve = []
        for index in range(1, len(ends) - 2):
            steps = max(2, round(math.dist(ends[index], ends[index + 1]) / Route.STEP))
            curve.extend(Route.between(ends[index - 1 : index + 3], step / steps) for step in range(steps))
        return [*curve, tuple(points[-1])]

    @staticmethod
    def between(four: list, share: float) -> tuple:
        """Returns the point of the curve between the second and the third of four points, whose pace follows their distances, so it never loops."""
        knots = [0.0]
        for before, after in itertools.pairwise(four):
            knots.append(knots[-1] + max(math.dist(before, after), 1e-6) ** 0.5)
        time = knots[1] + (knots[2] - knots[1]) * share

        level = list(four)
        for depth in range(1, 4):
            blended = []
            for index in range(4 - depth):
                low, high = knots[index if depth < 3 else 1], knots[index + depth if depth < 3 else 2]
                blended.append(Route.mix(level[index], level[index + 1], (time - low) / (high - low)))
            level = blended
        return level[0]

    @staticmethod
    def mix(first: tuple, second: tuple, share: float) -> tuple:
        return tuple(a + (b - a) * share for a, b in zip(first, second, strict=True))

    def length(self) -> float:
        return self.lengths[-1]

    def index(self, along: float) -> int:
        """Returns the step that lies the given meters after the start."""
        return min(range(len(self.lengths)), key=lambda index: abs(self.lengths[index] - along))

    def point(self, along: float) -> tuple:
        return self.points[self.index(along)]

    def heading(self, along: float) -> tuple:
        """Returns the level direction of the way at a place."""
        index = min(max(self.index(along), 1), len(self.points) - 2)
        before, after = self.points[index - 1], self.points[index + 1]
        flat = math.hypot(after[0] - before[0], after[2] - before[2])
        return ((after[0] - before[0]) / flat, (after[2] - before[2]) / flat)

    def beside(self, along: float, side: float, height: float = 0.0) -> tuple:
        """Returns the point that lies some meters to the right of the way, over its height."""
        point, (x, z) = self.point(along), self.heading(along)
        return (point[0] - z * side, point[1] + height, point[2] + x * side)

    def yaw(self, along: float) -> float:
        """Returns the turn around `y` of a thing that faces along the way with its negative `z`."""
        x, z = self.heading(along)
        return math.atan2(-x, -z)

    def distance(self, x: float, z: float) -> float:
        """Returns how far a point lies from the way, seen from above."""
        return min(math.hypot(point[0] - x, point[2] - z) for point in self.points)
