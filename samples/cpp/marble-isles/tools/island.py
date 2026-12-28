import math
import random

from haylen_art.color_mesh import ColorMesh
from haylen_art.mesh_shape import MeshShape


class Island:
    """An island that floats: a level top with a soft rim, a skirt of turf under it and a cone of rock that ends in a tip. The second texture coordinate of its mesh carries how deep each point lies under the top, from which the shader of the ground paints the layers."""

    # The outline below the rim: the depth as a share of the whole island, and the reach as a share of the top.
    CONE = ((0.16, 0.92), (0.36, 0.77), (0.60, 0.48), (0.82, 0.22), (1.0, 0.0))
    RIM = 0.45

    # The length of a side of the outline, and the bounds of how many sides an island has.
    SIDE = 1.2
    SIDES = (12, 56)

    def __init__(self, center: tuple, radius: float, seed: int, ice: bool = False) -> None:
        self.center = center
        self.radius = radius
        self.ice = ice
        self.depth = 1.15 * radius + 1.5
        chance = random.Random(seed)
        self.waves = [(count, chance.uniform(0.02, 0.05), chance.uniform(0, math.tau)) for count in (2, 3, 4, 5)]
        self.bumps = [(chance.randint(3, 7), chance.uniform(3.0, 8.0), chance.uniform(0, math.tau)) for _ in range(3)]

    def reach(self, angle: float) -> float:
        """Returns how far the rim lies from the middle in a direction."""
        return self.radius * (1.0 + sum(size * math.sin(count * angle + phase) for count, size, phase in self.waves))

    def share(self, x: float, z: float) -> float:
        """Returns how far out a point of the world lies, 1 at the rim."""
        across, along = x - self.center[0], z - self.center[2]
        return math.hypot(across, along) / self.reach(math.atan2(along, across))

    def rough(self, angle: float, depth: float) -> float:
        return sum(math.sin(count * angle + phase + depth * pitch) for count, pitch, phase in self.bumps) / len(self.bumps)

    def ring(self, angle: float, reach: float, height: float) -> tuple:
        return (self.center[0] + math.cos(angle) * reach, height, self.center[2] + math.sin(angle) * reach)

    def column(self, angle: float) -> list:
        """Returns the points from the middle of the top over the rim to the tip, each with its depth under the top."""
        rim = self.reach(angle)
        flat = rim - Island.RIM
        points = [(self.ring(angle, 0.0, self.center[1]), 0.0), (self.ring(angle, flat, self.center[1]), 0.0)]
        for turn in (math.pi / 4, math.pi / 2):
            under = Island.RIM * (1 - math.cos(turn))
            points.append((self.ring(angle, flat + Island.RIM * math.sin(turn), self.center[1] - under), under))
        for share, wide in Island.CONE:
            under = Island.RIM + (self.depth - Island.RIM) * share
            swell = 1.0 + 0.10 * self.rough(angle, share * 3) * min(1.0, share * 3) * (1 - share)
            points.append((self.ring(angle, rim * wide * swell, self.center[1] - under), under))
        return points

    def build(self, fine: float = 1.0) -> dict:
        """Returns the mesh of the island, whose outline has more sides the higher `fine` is. The top is one fan, whose normals all look up, so the rim alone bends the light."""
        sides = min(max(round(math.tau * self.radius / Island.SIDE * fine), Island.SIDES[0]), Island.SIDES[1])
        columns = [self.column(math.tau * side / sides) for side in range(sides)]
        grid = [[column[ring][0] for column in [*columns, columns[0]]] for ring in range(len(columns[0]))]

        mesh = MeshShape.empty()
        last = len(grid) - 1
        for ring, row in enumerate(grid):
            for side, point in enumerate(row):
                under = columns[side % sides][ring][1]
                inward = ColorMesh.grid_normal(grid, ring, side) or (0.0, 1.0, 0.0)
                mesh["positions"].append(point)
                mesh["normals"].append((0.0, 1.0, 0.0) if under == 0.0 else tuple(-value for value in inward))
                mesh["uvs"].append((0.0, under))

        across = sides + 1
        for ring in range(last):
            for side in range(sides):
                near = ring * across + side
                far = near + across
                if ring > 0:
                    mesh["indices"].extend((near, near + 1, far + 1))
                if ring + 1 < last:
                    mesh["indices"].extend((near, far + 1, far))
        return mesh
