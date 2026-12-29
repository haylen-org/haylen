import math
import random
from itertools import product
from typing import ClassVar


class CityPlan:
    """The plan of the city, in meters around its middle with north toward negative `z`: the streets with their lanes, the blocks with their buildings, what stands on the sidewalks, the park and the places of the missions. The same seed always gives the same city."""

    SEED = 243
    DISTRICTS: ClassVar[dict[str, tuple]] = {"old-town": (-160, -160), "downtown": (160, -160), "harbor": (-160, 160), "park": (160, 160)}

    # The streets run on a grid. A street is two lanes of 4 meters between sidewalks of 4 meters.
    LINES: ClassVar[list[int]] = [-240, -160, -80, 0, 80, 160, 240]
    HALF = 4.0
    LAND = 300.0
    CURB = 0.15
    SEA = -1.2
    FLOOR = -4.2
    CROSSWALK = (4.4, 6.6)
    # How far a traffic light stands from the middle of its crossing along both streets: behind the crosswalks, where the wheels of a car that cuts the corner do not reach it and nobody who crosses walks into it.
    SIGNAL = 7.0
    SQUARES = ((-120, -120), (120, -120), (-120, 120))

    # The meadow of the park takes four blocks, with a pond in it and three hills, each a place, a height and the radius of the ball that it is the top of.
    MEADOW = (84.0, 84.0, 236.0, 236.0)
    POND = (96.0, 96.0, 144.0, 132.0)
    HILLS: ClassVar[list[tuple]] = [(204.0, 204.0, 6.0, 40.0), (108.0, 212.0, 4.0, 40.0), (212.0, 116.0, 4.0, 40.0)]

    # Half the size of the garden in the middle of a yard.
    GARDEN = (14.0, 12.0)

    # The pond is 1.4 meters deep, and its south side is a ramp of 6 meters. The beach of the park falls from its flat part to the floor of the sea, besides the corner, a headland as high as the land.
    POND_FLOOR = -1.25
    BEACH = 268.0
    BEACH_END = 318.0

    # The ramps that lead out of the water, each the side of the city that its wall faces and its middle along the wall. A ramp is 4 meters wide, 14 long and rises along the wall.
    RAMPS: ClassVar[list[tuple]] = [
        ((-1, 0), -220.0),
        ((-1, 0), -140.0),
        ((-1, 0), -60.0),
        ((-1, 0), 30.0),
        ((-1, 0), 130.0),
        ((-1, 0), 215.0),
        ((0, -1), -220.0),
        ((0, -1), -140.0),
        ((0, -1), -60.0),
        ((0, -1), 60.0),
        ((0, -1), 140.0),
        ((0, -1), 220.0),
        ((1, 0), -220.0),
        ((1, 0), -140.0),
        ((1, 0), -60.0),
        ((0, 1), -240.0),
        ((0, 1), -140.0),
        ((0, 1), -60.0),
    ]
    RAMP = (4.0, 14.0, -2.6)

    # The buildings: half their width, how far they reach in front of their middle, the boxes that stop people and cars, each a size and the place of its middle, and the colors they have from afar.
    BUILDINGS: ClassVar[dict[str, dict]] = {
        "terrace": {"half": 10.1, "front": 6.74, "boxes": [((19.6, 13.0, 11.2), (0, 6.5, 0))], "color": (0.90, 0.62, 0.50), "roof": (0.62, 0.31, 0.28)},
        "cafe": {"half": 6.85, "front": 6.74, "boxes": [((13.0, 6.8, 11.0), (0, 3.4, 0))], "color": (0.60, 0.83, 0.72), "roof": (0.95, 0.45, 0.42)},
        "clock-tower": {"half": 4.4, "front": 4.4, "boxes": [((7.0, 20.0, 7.0), (0, 10.0, 0))], "color": (0.80, 0.43, 0.34), "roof": (0.13, 0.55, 0.60)},
        "tower": {"half": 8.78, "front": 9.65, "boxes": [((17.2, 23.4, 15.2), (0, 11.7, 0)), ((12.2, 16.0, 10.7), (0, 31.4, 0))], "color": (0.55, 0.77, 0.92), "roof": (0.95, 0.95, 0.98)},
        "office": {"half": 7.78, "front": 8.65, "boxes": [((15.2, 20.5, 13.2), (0, 10.25, 0))], "color": (0.70, 0.66, 0.88), "roof": (0.99, 0.92, 0.77)},
        "cinema": {"half": 9.3, "front": 10.39, "boxes": [((18.2, 10.9, 15.2), (0, 5.45, 0))], "color": (0.20, 0.23, 0.42), "roof": (0.95, 0.45, 0.42)},
        "warehouse": {"half": 10.5, "front": 7.12, "boxes": [((20.3, 6.4, 13.3), (0, 3.2, 0)), ((20.3, 1.8, 6.6), (0, 7.3, 0))], "color": (0.13, 0.55, 0.60), "roof": (0.95, 0.45, 0.42)},
        "market": {
            "half": 8.5,
            "front": 6.15,
            "boxes": [((16.0, 4.2, 3.4), (0, 2.1, -3.8)), ((14.0, 1.2, 1.5), (0, 0.6, 2.6)), ((17.0, 1.6, 12.0), (0, 5.2, 0))],
            "color": (0.95, 0.95, 0.98),
            "roof": (0.13, 0.55, 0.60),
        },
        "greenhouse": {"half": 7.3, "front": 4.2, "boxes": [((14.0, 4.4, 8.0), (0, 2.2, 0))], "color": (0.60, 0.83, 0.92), "roof": (0.80, 0.93, 0.97)},
        "crane": {"half": 4.35, "front": 14.21, "boxes": [((1.0, 9.0, 8.8), (-3.6, 4.5, 0)), ((1.0, 9.0, 8.8), (3.6, 4.5, 0))], "color": (1.0, 0.76, 0.22), "roof": (1.0, 0.76, 0.22)},
    }
    VARIANTS: ClassVar[dict[str, tuple]] = {
        "terrace": ("terrace", "terrace-sea", "terrace-rose"),
        "cafe": ("cafe", "cafe-peach"),
        "tower": ("tower", "tower-cream", "tower-mint"),
        "office": ("office", "office-peach"),
        "warehouse": ("warehouse", "warehouse-brick"),
    }

    # What lines the long and the short sides of the blocks of a district, the tree of its sidewalks, and what covers its blocks and its shore.
    STYLES: ClassVar[dict[str, dict]] = {
        "old-town": {
            "rows": (("terrace", "cafe", "terrace"), ("terrace", "terrace", "terrace"), ("cafe", "terrace", "cafe")),
            "ends": ("terrace", "cafe"),
            "tree": "oak",
            "yard": "yard",
            "shore": "grass",
        },
        "downtown": {"rows": (("tower", "office", "tower"), ("office", "tower", "office"), ("office", "cinema", "tower")), "ends": ("office",), "tree": "cypress", "yard": "paved", "shore": "paved"},
        "harbor": {"rows": (("warehouse", "warehouse"), ("cafe", "warehouse", "cafe"), ("warehouse", "market", "warehouse")), "ends": ("warehouse",), "tree": "palm", "yard": "yard", "shore": "paved"},
        "park": {"rows": (("terrace", "cafe", "terrace"), ("cafe", "greenhouse", "cafe")), "ends": ("cafe",), "tree": "oak", "yard": "grass", "shore": "sand"},
    }
    LANDMARKS: ClassVar[dict[str, str]] = {"old-town": "clock-tower", "downtown": "cinema", "harbor": "market"}

    # The four sides of a block, each its direction outward and the yaw of what faces the street there.
    SIDES = ((0, 1, 0.0), (0, -1, math.pi), (1, 0, math.pi / 2), (-1, 0, -math.pi / 2))

    def __init__(self) -> None:
        self.random = random.Random(CityPlan.SEED)
        self.placed = {name: [] for name in CityPlan.DISTRICTS}
        self.names = {name: {} for name in CityPlan.DISTRICTS}
        self.solids = []
        self.patrols = []
        self.marks = {}
        self.crossings = [(x, z) for x, z in product(CityPlan.LINES, CityPlan.LINES) if not CityPlan.in_meadow(x, z)]
        self.streets = self.lay_streets()
        self.lanes = self.lay_lanes()
        self.blocks = [(x, z) for x, z in product((-200, -120, -40, 40, 120, 200), repeat=2) if not CityPlan.in_meadow(x, z)]
        self.build_blocks()
        self.build_shore()
        self.build_park()
        self.build_signals()

    @staticmethod
    def in_meadow(x: float, z: float) -> bool:
        x0, z0, x1, z1 = CityPlan.MEADOW
        return x0 < x < x1 and z0 < z < z1

    @staticmethod
    def district(x: float, z: float) -> str:
        return ("downtown" if x > 0 else "old-town") if z < 0 else ("park" if x > 0 else "harbor")

    # The streets and their lanes.

    def lay_streets(self) -> list:
        """Returns the streets, each the two crossings that it joins."""
        streets = []
        for x, z in self.crossings:
            for other in ((x + 80, z), (x, z + 80)):
                if other in self.crossings and not CityPlan.in_meadow((x + other[0]) / 2, (z + other[1]) / 2):
                    streets.append(((x, z), other))
        return streets

    def lay_lanes(self) -> list:
        """Returns the lanes, two for each street, which keep to the right, each with the lanes that follow it past its crossing."""
        lanes = []
        for first, second in self.streets:
            for start, end in ((first, second), (second, first)):
                dx, dz = (end[0] - start[0]) / 80, (end[1] - start[1]) / 80
                side = (-dz * 2.0, dx * 2.0)
                begin = (start[0] + dx * 7.6 + side[0], start[1] + dz * 7.6 + side[1])
                finish = (end[0] - dx * 7.6 + side[0], end[1] - dz * 7.6 + side[1])
                lanes.append({"start": start, "end": end, "from": begin, "to": finish})
        for lane in lanes:
            lane["next"] = [index for index, other in enumerate(lanes) if other["start"] == lane["end"] and other["end"] != lane["start"]]
        return lanes

    # The blocks and their buildings.

    def place(self, prefab: str, x: float, z: float, y: float = CURB, yaw: float = 0.0, tags: tuple = ()) -> None:
        """Places a prefab of `content/prefabs/` in the district it stands in."""
        district = CityPlan.district(x, z)
        base = prefab.split("/")[1]
        count = self.names[district][base] = self.names[district].get(base, 0) + 1
        self.placed[district].append({"prefab": prefab, "name": f"{base}-{count}", "position": (x, y, z), "yaw": yaw, "tags": tags})

    def building(self, kind: str, x: float, z: float, yaw: float) -> None:
        name = self.random.choice(CityPlan.VARIANTS.get(kind, (kind,)))
        self.place(f"buildings/{name}", x, z, yaw=yaw)
        turned = abs(math.sin(yaw)) > 0.5
        for size, middle in CityPlan.BUILDINGS[kind]["boxes"]:
            if middle[1] - size[1] / 2 < 2.0:
                ox, oz = CityPlan.turn(middle[0], middle[2], yaw)
                half = (size[2] / 2, size[0] / 2) if turned else (size[0] / 2, size[2] / 2)
                self.solids.append((x + ox, z + oz, *half, middle[1] + size[1] / 2, kind))

    @staticmethod
    def turn(x: float, z: float, yaw: float) -> tuple:
        """Returns a place turned around `y`, as the nodes turn."""
        return x * math.cos(yaw) + z * math.sin(yaw), z * math.cos(yaw) - x * math.sin(yaw)

    def build_blocks(self) -> None:
        for x, z in self.blocks:
            district = CityPlan.district(x, z)
            if (x, z) in CityPlan.SQUARES:
                self.build_square(x, z, district)
            else:
                self.build_rows(x, z, district)
            self.furnish(x, z, CityPlan.STYLES[district]["tree"])

    def build_rows(self, x: float, z: float, district: str) -> None:
        """Lines the four sides of a block with buildings around a yard, which the gaps between them lead to."""
        style = CityPlan.STYLES[district]
        for dx, dz, yaw in CityPlan.SIDES:
            if dz:
                self.build_row(x, z + dz * 31.6, dz, yaw, self.random.choice(style["rows"]))
            elif self.random.random() < 0.6:
                kind = self.random.choice(style["ends"])
                self.building(kind, x + dx * (31.6 - CityPlan.BUILDINGS[kind]["front"]), z, yaw)
        self.fill_yard(x, z, style["tree"])

    def build_row(self, x: float, line: float, dz: int, yaw: float, row: tuple) -> None:
        """Places a row of buildings along `x`, whose fronts stand on the line, with even gaps between them."""
        width = 2 * sum(CityPlan.BUILDINGS[kind]["half"] for kind in row)
        gap = (63.0 - width) / (len(row) - 1)
        along = -31.5
        for kind in row:
            half = CityPlan.BUILDINGS[kind]["half"]
            self.building(kind, x + along + half, line - dz * CityPlan.BUILDINGS[kind]["front"], yaw)
            along += 2 * half + gap

    def fill_yard(self, x: float, z: float, tree: str) -> None:
        """Puts trees, crates and barrels in a yard, and a robot on patrol in most of them."""
        for ox, oz in ((-9, -9), (9, 9), (10, -8)):
            self.place(f"props/{tree}", x + ox + self.random.uniform(-1, 1), z + oz + self.random.uniform(-1, 1), yaw=self.random.uniform(0, math.tau))
        ox, oz = self.random.choice(((-8, 7), (-6, 10), (7, 3)))
        for step in range(3):
            self.place("props/crate", x + ox + 1.12 * step, z + oz, CityPlan.CURB + 0.5)
        self.place("props/crate", x + ox + 0.56, z + oz, CityPlan.CURB + 1.5, 0.3)
        for step in range(2):
            self.place("props/barrel", x - ox + 0.8 * step, z - oz, CityPlan.CURB + 0.455)
        if self.random.random() < 0.75:
            self.patrol(self.random.choice(("sweeper", "sweeper", "courier", "lifter")), x, z, 5.0, 4.5)

    def patrol(self, kind: str, x: float, z: float, half_x: float, half_z: float) -> None:
        """Adds a robot that walks around a place."""
        self.patrols.append((kind, [(x - half_x, z - half_z), (x + half_x, z - half_z), (x + half_x, z + half_z), (x - half_x, z + half_z)]))

    def build_square(self, x: float, z: float, district: str) -> None:
        """Builds the open square of a district, with its landmark, its relay and the workshop kiosk of the mechanic."""
        self.building(CityPlan.LANDMARKS[district], x, z - 16.0, 0.0)
        if district == "harbor":
            self.building("market", x - 20.0, z + 14.0, math.pi / 2)
        else:
            self.place("props/fountain", x, z + 6.0)
            self.solids.append((x, z + 6.0, 2.9, 2.9, 1.0, "fountain"))
        self.landmarks(district, (x + 24.0, z - 22.0), (x - 22.0, z - 24.0), (x, z + 4.0))

        tree = CityPlan.STYLES[district]["tree"]
        for ox, oz in ((-26, 26), (26, 26), (-14, 26), (14, 26), (26, 4), (-27, -6)):
            self.place(f"props/{tree}", x + ox, z + oz, yaw=self.random.uniform(0, math.tau))
        for ox, oz, yaw in ((-8, 6, math.pi / 2), (8, 6, -math.pi / 2), (0, 15, math.pi), (20, 15, math.pi)):
            self.place("props/bench", x + ox, z + oz, yaw=yaw)
        for ox in (-9, -3, 3, 9):
            self.place("props/planter", x + ox, z + 29.0)

        self.patrol("lifter", x, z + 8.0, 14.0, 10.0)
        self.patrol("sweeper", x, z + 10.0, 11.0, 9.0)

    def landmarks(self, district: str, relay: tuple, kiosk: tuple, square: tuple, height: float = CURB) -> None:
        """Places the relay and the kiosk of a district, and keeps where they and its square lie for the missions."""
        self.place("buildings/relay", *relay, height)
        self.place("props/kiosk", *kiosk)
        self.solids.append((*relay, 2.2, 2.2, 15.0, "relay"))
        self.solids.append((*kiosk, 1.6, 1.3, 3.0, "kiosk"))
        self.marks[district] = {"relay": (relay[0], height, relay[1]), "kiosk": (kiosk[0], CityPlan.CURB, kiosk[1]), "square": (square[0], CityPlan.CURB, square[1])}

    def furnish(self, x: float, z: float, tree: str) -> None:
        """Furnishes the edge of the sidewalks of a block, and leaves their inner half to the people who walk."""
        for index, side in enumerate(CityPlan.SIDES):
            lamp = 15.0 if index % 2 else -15.0
            self.along("props/lamp", x, z, side, lamp, 35.4)
            for step in (-25.0, 0.0, 25.0):
                self.along(f"props/{tree}", x, z, side, step, 34.9)
            spots = [spot for spot in (-20.0, -8.0, 8.0, 20.0) if abs(spot - lamp) > 3.0]
            self.random.shuffle(spots)
            for prop, spot in zip(self.random.sample(("bench", "bin", "hydrant", "mailbox", "planter"), 3), spots, strict=False):
                self.along(f"props/{prop}", x, z, side, spot, 34.9, CityPlan.CURB + (0.51 if prop == "bin" else 0.0))

    def along(self, prefab: str, x: float, z: float, side: tuple, step: float, out: float, y: float = CURB) -> None:
        """Places a prefab on a side of a block, a `step` along it from its middle and `out` of the middle of the block."""
        dx, dz, yaw = side
        self.place(prefab, x + dx * out + abs(dz) * step, z + dz * out + abs(dx) * step, y, yaw)

    # The shore, the park and the crossings.

    def build_shore(self) -> None:
        """Furnishes the strip between the outer streets and the sea: the quay of the harbor, the promenades and the beach of the park."""
        for step in range(-280, 281, 16):
            for dx, dz, yaw in CityPlan.SIDES:
                x, z = dx * 254.0 + abs(dz) * step, dz * 254.0 + abs(dx) * step
                if dx and abs(step) > 236:
                    continue
                district = CityPlan.district(x, z)
                tree = "palm" if district == "park" else CityPlan.STYLES[district]["tree"]
                self.place(f"props/{'bollard' if district == 'harbor' and step % 32 == 0 else tree}", x, z, yaw=self.random.uniform(0, math.tau))
                if step % 48 == 8 and district != "park":
                    self.place("props/bench", x + dx * 34.0 + abs(dz) * 3, z + dz * 34.0 + abs(dx) * 3, yaw=yaw)
                out = 7.0 if district == "park" else 18.0
                self.plant_shore(x + dx * out, z + dz * out, district, tree)
        self.build_quay()
        for x, z in ((-262.0, 60.0), (-60.0, 262.0), (-262.0, -100.0), (100.0, -262.0), (262.0, -60.0)):
            self.patrol("courier" if z < 0 else "sweeper", x, z, 6.0, 6.0)

    def plant_shore(self, x: float, z: float, district: str, tree: str) -> None:
        """Furnishes the middle of the shore and leaves the promenade at the water free: trees and bushes on grass, parasols on the beach and planters downtown."""
        shore = CityPlan.shore(x, z)
        x, z = x + self.random.uniform(-3, 3), z + self.random.uniform(-3, 3)
        if shore == "sand":
            self.place("props/parasol", x, z, yaw=self.random.uniform(0, math.tau))
        elif shore == "grass" and self.random.random() < 0.55:
            self.place(f"props/{tree}", x, z, yaw=self.random.uniform(0, math.tau))
        elif shore == "grass":
            for step in range(2):
                self.place("props/bush", x + 2.3 * step, z + 0.6 * step, yaw=self.random.uniform(0, math.tau))
        elif district == "downtown":
            for step in range(2):
                self.place("props/planter", x + 2.4 * step, z)

    def build_quay(self) -> None:
        """Puts the cranes, the boats and the cargo of the harbor on its quay."""
        for step in (56.0, 136.0, 200.0):
            self.building("crane", -288.0, step, -math.pi / 2)
        for step in (-216.0, -136.0, -56.0):
            self.building("crane", step, 288.0, 0.0)
        for x, z, yaw in ((-306.0, 90.0, 0.0), (-306.0, 172.0, 0.1), (-180.0, 306.0, 1.6), (-96.0, 306.0, 1.5), (-20.0, 306.0, 1.7)):
            self.place("props/boat", x, z, CityPlan.SEA, yaw, ("float",))
        for x, z in ((-270.0, 30.0), (-272.0, 100.0), (-268.0, 168.0), (-176.0, 270.0), (-100.0, 272.0), (-30.0, 268.0)):
            for ox, oz, height in ((0, 0, 0.5), (1.1, 0, 0.5), (0, 1.1, 0.5), (1.1, 1.1, 0.5), (0.5, 0.5, 1.5)):
                self.place("props/crate", x + ox, z + oz, CityPlan.CURB + height)
            for step in range(3):
                self.place("props/barrel", x - 2.4, z + 0.8 * step, CityPlan.CURB + 0.455)

        # The containers stand in rows between the cranes, some of them on top of another.
        for step in (-196.0, -156.0, -116.0, -76.0, -36.0):
            for row in range(3):
                self.stack(step + 3.0 * row, 279.0)
                self.stack(-279.0, step * -1.0 + 3.0 * row)

    def stack(self, x: float, z: float) -> None:
        """Puts one or two containers of a random color on the quay."""
        yaw = 0.0 if z > 244.0 else math.pi / 2
        for level in range(self.random.choice((1, 1, 2))):
            self.place(f"props/container-{self.random.choice(('coral', 'teal', 'yellow', 'sky'))}", x, z, CityPlan.CURB + 2.6 * level, yaw)
        self.solids.append((x, z, *((1.3, 3.0) if yaw == 0.0 else (3.0, 1.3)), 2.6, "container"))

    @staticmethod
    def hill_height(x: float, z: float) -> float:
        """Returns the height of the hills of the park above its meadow."""
        height = 0.0
        for cx, cz, rise, radius in CityPlan.HILLS:
            left = radius * radius - (x - cx) ** 2 - (z - cz) ** 2
            if left > 0:
                height = max(height, rise - radius + math.sqrt(left))
        return height

    def build_park(self) -> None:
        """Builds the meadow: a relay on the highest hill, a bandstand beside the paths and trees around the pond."""
        x, z, rise, _ = CityPlan.HILLS[0]
        self.landmarks("park", (x, z), (176.0, 142.0), (140.0, 185.0), CityPlan.CURB + rise - 0.1)
        self.place("buildings/bandstand", 140.0, 172.0)
        self.solids.append((140.0, 172.0, 5.0, 5.0, 1.0, "bandstand"))
        self.plant_trees([(140.0, 172.0, 9.0), (140.0, 185.0, 10.0), (176.0, 142.0, 6.0), (x, z, 5.0)])
        for px, pz, yaw in ((104.0, 135.0, math.pi), (120.0, 135.0, math.pi), (136.0, 135.0, math.pi), (158.6, 112.0, math.pi / 2), (158.6, 200.0, math.pi / 2)):
            self.place("props/bench", px, pz, yaw=yaw)
        for px, pz in ((170.0, 148.0), (154.0, 156.0), (154.0, 100.0), (170.0, 220.0)):
            self.place("props/lamp", px, pz, yaw=self.random.uniform(0, math.tau))
        for kind, px, pz in (("lifter", 196.0, 176.0), ("sweeper", 146.0, 192.0), ("courier", 176.0, 100.0), ("sweeper", 122.0, 190.0), ("lifter", 178.0, 214.0)):
            self.patrol(kind, px, pz, 7.0, 6.0)

    def plant_trees(self, taken: list) -> None:
        """Plants the trees and the bushes of the meadow away from the pond, the paths and the places that are taken, each a place with the radius around it."""
        x0, z0, x1, z1 = CityPlan.POND
        count = 0
        while count < 64:
            x, z = self.random.uniform(88, 232), self.random.uniform(88, 232)
            wet = x0 - 3 < x < x1 + 3 and z0 - 3 < z < z1 + 3
            path = abs(z - 152) < 4.5 or abs(x - 162) < 4.5
            if wet or path or any(math.dist((x, z), spot[:2]) < spot[2] for spot in taken):
                continue
            kind = self.random.choice(("oak", "oak", "cypress", "bush"))
            self.place(f"props/{kind}", x, z, CityPlan.CURB + CityPlan.hill_height(x, z), self.random.uniform(0, math.tau))
            taken.append((x, z, 4.5))
            count += 1

    def build_signals(self) -> None:
        """Places a traffic light for each lane that reaches an inner crossing, on the corner to its right."""
        for lane in self.lanes:
            x, z = lane["end"]
            if abs(x) == 240 or abs(z) == 240:
                continue
            dx, dz = (x - lane["start"][0]) / 80, (z - lane["start"][1]) / 80
            self.place("props/signal", x - (dx + dz) * CityPlan.SIGNAL, z - (dz - dx) * CityPlan.SIGNAL, yaw=math.atan2(-dx, -dz), tags=("signal-x" if dx else "signal-z",))

    # The ground.

    def crosswalks(self) -> list:
        """Returns the crosswalks, each its box on the ground and whether people cross it along `x`."""
        near, far = CityPlan.CROSSWALK
        boxes = []
        for first, second in self.streets:
            for (x, z), (ox, oz) in ((first, second), (second, first)):
                dx, dz = (ox - x) / 80, (oz - z) / 80
                if dx:
                    low, high = sorted((x + dx * near, x + dx * far))
                    boxes.append((low, z - 4.0, high, z + 4.0, False))
                else:
                    low, high = sorted((z + dz * near, z + dz * far))
                    boxes.append((x - 4.0, low, x + 4.0, high, True))
        return boxes

    def slabs(self) -> list:
        """Returns the raised slabs of the ground, each its box, what covers its inside and whether a sidewalk runs around it."""
        slabs = []
        for x, z in self.blocks:
            cover = "square" if (x, z) in CityPlan.SQUARES else CityPlan.STYLES[CityPlan.district(x, z)]["yard"]
            slabs.append(((x - 36.0, z - 36.0, x + 36.0, z + 36.0), cover, True))
        slabs.append((CityPlan.MEADOW, "grass", True))
        inner, land, beach, end = 244.0, CityPlan.LAND, CityPlan.BEACH, CityPlan.BEACH_END
        for box in (
            (-land, -land, 0.0, -inner),
            (0.0, -land, land, -inner),
            (-land, inner, 0.0, land),
            (0.0, inner, beach, beach),
            (-land, -inner, -inner, 0.0),
            (-land, 0.0, -inner, inner),
            (inner, -inner, land, 0.0),
            (inner, 0.0, beach, inner),
        ):
            slabs.append((box, CityPlan.shore((box[0] + box[2]) / 2, (box[1] + box[3]) / 2), False))
        slabs.append(((beach, beach, end, end), "grass", False))
        return slabs

    @staticmethod
    def slopes() -> list:
        """Returns the slopes of the ground, each its box, the axis that it changes along, its height at the low end and at the high end of that axis and what covers it: the beach of the park and the ramp of its pond."""
        x0, _, x1, z1 = CityPlan.POND
        beach, end, top, bottom = CityPlan.BEACH, CityPlan.BEACH_END, CityPlan.CURB, CityPlan.FLOOR
        middle = (x0 + x1) / 2
        return [
            ((beach, 0.0, end, beach), "x", top, bottom, "sand"),
            ((0.0, beach, beach, end), "z", top, bottom, "sand"),
            ((middle - 10.0, z1 - 6.0, middle + 10.0, z1), "z", CityPlan.POND_FLOOR, top, "sand"),
        ]

    @staticmethod
    def ramps() -> list:
        """Returns the ramps that lead out of the water, in the form of the slopes."""
        width, length, low = CityPlan.RAMP
        ramps = []
        for (dx, dz), middle in CityPlan.RAMPS:
            near, far = sorted(((dx + dz) * CityPlan.LAND, (dx + dz) * (CityPlan.LAND + width)))
            start, end = middle - length / 2, middle + length / 2
            box = (near, start, far, end) if dx else (start, near, end, far)
            ramps.append((box, "z" if dx else "x", low, CityPlan.CURB, "paved"))
        return ramps

    @staticmethod
    def parapets() -> list:
        """Returns the low walls along the water of the old town and downtown, each its box, which open at the ramps."""
        land, half, gap = CityPlan.LAND, 0.4, CityPlan.RAMP[1] / 2
        walls = []
        for (dx, dz), limits in (((-1, 0), (-land, 0.0)), ((0, -1), (-land, 0.0)), ((0, -1), (0.0, land)), ((1, 0), (-land, 0.0))):
            cuts = sorted(middle for side, middle in CityPlan.RAMPS if side == (dx, dz) and limits[0] < middle < limits[1])
            edges = [limits[0], *(edge for middle in cuts for edge in (middle - gap, middle + gap)), limits[1]]
            near, far = sorted(((dx + dz) * land, (dx + dz) * (land - half)))
            for start, end in zip(edges[::2], edges[1::2], strict=True):
                walls.append((near, start, far, end) if dx else (start, near, end, far))
        return walls

    @staticmethod
    def shore(x: float, z: float) -> str:
        return CityPlan.STYLES[CityPlan.district(x, z)]["shore"]
