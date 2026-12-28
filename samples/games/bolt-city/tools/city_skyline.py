import math
from typing import ClassVar

from city_ground import CityGround
from city_plan import CityPlan

from haylen_art.color_mesh import ColorMesh


class CitySkyline:
    """Builds the light view of a district that shows while the district is far away: its ground, its buildings as plain blocks with rows of windows, and its trees as round crowns, all in one mesh."""

    WINDOW = (0.30, 0.42, 0.60)
    STONE = (0.72, 0.73, 0.78)
    STOREY = 3.2

    # The blocks of each building, each a size, the middle of its bottom, the color of its walls, the color of its roof and whether it has windows.
    BRICK, PEACH, CREAM = (0.80, 0.43, 0.34), (0.97, 0.71, 0.53), (0.99, 0.92, 0.77)
    MINT, SKY, LILAC = (0.60, 0.83, 0.72), (0.55, 0.77, 0.92), (0.70, 0.66, 0.88)
    TEAL, CORAL, NAVY = (0.13, 0.55, 0.60), (0.95, 0.45, 0.42), (0.20, 0.23, 0.42)
    WHITE, YELLOW, ROOF = (0.95, 0.95, 0.98), (1.0, 0.76, 0.22), (0.62, 0.31, 0.28)
    BLOCKS: ClassVar[dict[str, list]] = {
        "terrace": [((6.4, 11.0, 11.0), (-6.4, 0, 0), BRICK, NAVY, True), ((6.4, 14.5, 11.0), (0, 0, 0), PEACH, ROOF, True), ((6.4, 11.0, 11.0), (6.4, 0, 0), CREAM, NAVY, True)],
        "terrace-sea": [((6.4, 11.0, 11.0), (-6.4, 0, 0), MINT, NAVY, True), ((6.4, 14.5, 11.0), (0, 0, 0), CREAM, ROOF, True), ((6.4, 11.0, 11.0), (6.4, 0, 0), SKY, NAVY, True)],
        "terrace-rose": [((6.4, 11.0, 11.0), (-6.4, 0, 0), LILAC, NAVY, True), ((6.4, 14.5, 11.0), (0, 0, 0), CORAL, ROOF, True), ((6.4, 11.0, 11.0), (6.4, 0, 0), PEACH, NAVY, True)],
        "cafe": [((13.0, 6.8, 11.0), (0, 0, 0), MINT, WHITE, True)],
        "cafe-peach": [((13.0, 6.8, 11.0), (0, 0, 0), PEACH, WHITE, True)],
        "clock-tower": [((7.0, 20.0, 7.0), (0, 0, 0), BRICK, TEAL, False), ((3.6, 5.0, 3.6), (0, 20.0, 0), TEAL, TEAL, False)],
        "tower": [((17.0, 23.4, 15.0), (0, 0, 0), SKY, WHITE, True), ((12.2, 19.2, 10.7), (0, 23.4, 0), SKY, WHITE, True)],
        "tower-cream": [((17.0, 23.4, 15.0), (0, 0, 0), CREAM, WHITE, True), ((12.2, 19.2, 10.7), (0, 23.4, 0), CREAM, WHITE, True)],
        "tower-mint": [((17.0, 23.4, 15.0), (0, 0, 0), MINT, WHITE, True), ((12.2, 19.2, 10.7), (0, 23.4, 0), MINT, WHITE, True)],
        "office": [((15.0, 20.5, 13.0), (0, 0, 0), LILAC, CREAM, True)],
        "office-peach": [((15.0, 20.5, 13.0), (0, 0, 0), PEACH, CREAM, True)],
        "cinema": [((18.0, 10.9, 15.0), (0, 0, 0), NAVY, CORAL, False)],
        "warehouse": [((20.3, 7.4, 13.3), (0, 0, 0), TEAL, CORAL, False)],
        "warehouse-brick": [((20.3, 7.4, 13.3), (0, 0, 0), BRICK, NAVY, False)],
        "market": [((16.6, 6.0, 11.6), (0, 0, 0), WHITE, TEAL, False)],
        "greenhouse": [((14.0, 4.4, 8.0), (0, 0, 0), (0.72, 0.88, 0.94), WHITE, False)],
        "crane": [((6.4, 11.8, 5.6), (0, 0, 0), CORAL, CORAL, False), ((3.8, 3.2, 6.6), (0, 11.8, -1.6), CREAM, CREAM, False), ((1.2, 1.2, 14.0), (0, 17.0, 7.0), CORAL, CORAL, False)],
        "relay": [((2.4, 10.6, 2.4), (0, 0, 0), YELLOW, YELLOW, False), ((1.4, 4.0, 1.4), (0, 10.6, 0), CREAM, CREAM, False)],
        "bandstand": [((8.6, 4.4, 8.6), (0, 0, 0), WHITE, TEAL, False), ((4.6, 1.8, 4.6), (0, 4.4, 0), TEAL, TEAL, False)],
    }

    BLOCKS |= {f"container-{name}": [((2.4, 2.6, 6.0), (0, 0, 0), color, color, False)] for name, color in (("coral", CORAL), ("teal", TEAL), ("yellow", YELLOW), ("sky", SKY))}

    # The crowns of the trees, each a middle, the radii and the color.
    TREES: ClassVar[dict[str, tuple]] = {
        "oak": ((0.0, 3.5, 0.0), (1.8, 1.8, 1.6), (0.36, 0.64, 0.31)),
        "cypress": ((0.0, 2.4, 0.0), (0.95, 2.2, 0.95), (0.20, 0.51, 0.35)),
        "palm": ((0.0, 4.8, 0.0), (1.7, 0.6, 1.7), (0.36, 0.64, 0.31)),
    }

    def __init__(self, plan: CityPlan, district: str) -> None:
        self.placed = plan.placed[district]
        self.ground = CityGround(plan, district)

    def build(self) -> ColorMesh:
        mesh = self.ground.far()
        for item in self.placed:
            name = item["prefab"].split("/")[1]
            for block in CitySkyline.BLOCKS.get(name, ()):
                self.build_block(item, block)
            if name in CitySkyline.TREES:
                middle, radii, color = CitySkyline.TREES[name]
                place = tuple(value + move for value, move in zip(item["position"], middle, strict=True))
                mesh.ellipsoid(place, radii, ColorMesh.two_tone(color, tuple(value * 0.72 for value in color)), rings=3, segments=5)
        return mesh

    def build_block(self, item: dict, block: tuple) -> None:
        """Adds a block of a building, whose walls hold a row of windows for each storey."""
        (width, height, depth), (mx, my, mz), wall, roof, windows = block
        x, y, z = item["position"]
        corners = []
        for px, pz in ((mx - width / 2, mz - depth / 2), (mx - width / 2, mz + depth / 2), (mx + width / 2, mz + depth / 2), (mx + width / 2, mz - depth / 2)):
            tx, tz = CityPlan.turn(px, pz, item["yaw"])
            corners.append((x + tx, z + tz))
        bottom, top = y + my, y + my + height
        self.ground.polygon([(cx, top, cz) for cx, cz in corners], roof)
        rows = CitySkyline.rows(bottom, top) if windows else []
        for start, end in zip(corners, corners[1:] + corners[:1], strict=True):
            self.wall(start, end, (bottom, top), wall, "paint")
            out = CitySkyline.outward(start, end)
            first, second = ((cx + out[0], cz + out[1]) for cx, cz in (start, end))
            for row in rows:
                self.wall(first, second, row, CitySkyline.WINDOW, "window")

    def wall(self, start: tuple, end: tuple, heights: tuple, color: tuple, part: str) -> None:
        """Adds an upright face between two corners of a block and two heights."""
        low, high = heights
        self.ground.polygon([(start[0], low, start[1]), (end[0], low, end[1]), (end[0], high, end[1]), (start[0], high, start[1])], color, part)

    @staticmethod
    def outward(start: tuple, end: tuple) -> tuple:
        """Returns the way out of a wall that lays its windows 20 centimeters before it, which keeps them apart from it even at the end of the view."""
        along = end[0] - start[0], end[1] - start[1]
        length = math.hypot(*along)
        return -along[1] / length * 0.2, along[0] / length * 0.2

    @staticmethod
    def rows(bottom: float, top: float) -> list:
        """Returns the rows of windows of a wall, one for each storey, each its two heights."""
        count = math.floor((top - bottom + 0.01) / CitySkyline.STOREY)
        return [(bottom + CitySkyline.STOREY * storey + 1.2, bottom + CitySkyline.STOREY * storey + 2.5) for storey in range(count)]
