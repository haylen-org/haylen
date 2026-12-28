import math
from itertools import pairwise
from typing import ClassVar

from city_plan import CityPlan

from haylen_art.color_mesh import ColorMesh
from haylen_art.vector_math import VectorMath


class CityGround:
    """Builds the ground of a district: the streets with their markings, the raised blocks, the park, the beach and the walls of the shore, and the solid shapes under all of it. Neighboring faces share their corners, so no gap shows between them."""

    ASPHALT = (0.33, 0.35, 0.47)
    PAINT = (0.97, 0.95, 0.88)
    CURB = (0.86, 0.85, 0.88)
    WALL = (0.62, 0.61, 0.68)
    WATER = (0.29, 0.66, 0.80)
    PATH = (0.90, 0.80, 0.62)
    HILL = (0.50, 0.76, 0.37)

    # What covers the blocks, two colors for each cover, which its tiles take in turns.
    COVERS: ClassVar[dict[str, tuple]] = {
        "walk": ((0.79, 0.77, 0.82), (0.75, 0.73, 0.79)),
        "yard": ((0.88, 0.76, 0.62), (0.84, 0.72, 0.58)),
        "paved": ((0.72, 0.71, 0.80), (0.70, 0.69, 0.785)),
        "square": ((0.96, 0.88, 0.76), (0.95, 0.82, 0.71)),
        "grass": ((0.50, 0.76, 0.37), (0.48, 0.74, 0.355)),
        "sand": ((0.97, 0.87, 0.65), (0.95, 0.84, 0.61)),
    }

    # The bars of a crosswalk across a street, and the dashes of its middle line along it.
    BARS: ClassVar[list[tuple]] = [(-3.4, -2.6), (-1.8, -1.0), (-0.4, 0.4), (1.0, 1.8), (2.6, 3.4)]
    STOP = (7.0, 7.4)
    DASHES: ClassVar[list[tuple]] = [(-26.0 + 8.0 * step, -22.0 + 8.0 * step) for step in range(7)]

    def __init__(self, plan: CityPlan, district: str) -> None:
        self.plan = plan
        self.district = district
        self.mesh = ColorMesh()

    def holds(self, x: float, z: float) -> bool:
        return CityPlan.district(x, z) == self.district

    @staticmethod
    def middle(box: tuple) -> tuple:
        return (box[0] + box[2]) / 2, (box[1] + box[3]) / 2

    def slabs(self) -> list:
        return [slab for slab in self.plan.slabs() if self.holds(*CityGround.middle(slab[0]))]

    def slopes(self) -> list:
        return [slope for slope in CityPlan.slopes() if self.holds(*CityGround.middle(slope[0]))]

    def ramps(self) -> list:
        return [ramp for ramp in CityPlan.ramps() if self.holds(*CityGround.middle(ramp[0]))]

    def parapets(self) -> list:
        return [box for box in CityPlan.parapets() if self.holds(*CityGround.middle(box))]

    # The faces.

    def polygon(self, corners: list, color: tuple, part: str = "paint") -> None:
        """Adds a flat face whose corners run counter-clockwise as seen from its front."""
        across = VectorMath.cross(ColorMesh.subtract(corners[1], corners[0]), ColorMesh.subtract(corners[2], corners[0]))
        normal, lists = VectorMath.normalize(across), self.mesh.lists(part)
        first = len(lists["positions"])
        for corner in corners:
            self.mesh.vertex(lists, corner, normal, ColorMesh.plain(color))
        for step in range(1, len(corners) - 1):
            ColorMesh.triangle(lists, (first, first + step, first + step + 1))

    def tile(self, box: tuple, height: float, color: tuple) -> None:
        x0, z0, x1, z1 = box
        self.polygon([(x0, height, z0), (x0, height, z1), (x1, height, z1), (x1, height, z0)], color)

    def tiles(self, xs: list, zs: list, height: float, look) -> None:
        """Adds the tiles between the lines of a grid in the colors of `look(x, z)`, which returns nothing for a hole."""
        for x0, x1 in pairwise(xs):
            for z0, z1 in pairwise(zs):
                color = look((x0 + x1) / 2, (z0 + z1) / 2)
                if color:
                    self.tile((x0, z0, x1, z1), height, color)

    def walls(self, box: tuple, tops: tuple, bottom: float, color: tuple) -> None:
        """Adds the four sides of a block that face outward, whose upper corners have the heights of `tops`, in the order of the corners of the box around `y`."""
        x0, z0, x1, z1 = box
        corners = [(x0, z0), (x0, z1), (x1, z1), (x1, z0)]
        for index, (start, end) in enumerate(zip(corners, corners[1:] + corners[:1], strict=True)):
            high, following = tops[index], tops[(index + 1) % 4]
            if max(high, following) - bottom > 0.001:
                face = [(start[0], bottom, start[1]), (end[0], bottom, end[1]), (end[0], following, end[1]), (start[0], high, start[1])]
                self.polygon([point for step, point in enumerate(face) if point not in face[:step]], color)

    @staticmethod
    def cuts(start: float, end: float, size: float, extra: tuple = ()) -> list:
        """Returns the lines of a grid from `start` to `end` with tiles of about the size, and the extra lines between them."""
        count = max(1, round((end - start) / size))
        lines = {round(start + (end - start) * step / count, 3) for step in range(count + 1)}
        return sorted({line for line in lines if all(abs(line - other) > 1.0 for other in extra)} | {start, end} | {other for other in extra if start < other < end})

    # The streets.

    def build_streets(self) -> None:
        for x, z in self.plan.crossings:
            if self.holds(x, z):
                self.build_crossing(x, z)
        for first, second in self.plan.streets:
            x, z = (first[0] + second[0]) / 2, (first[1] + second[1]) / 2
            if self.holds(x, z):
                self.build_street(x, z, first[1] == second[1])

    def build_crossing(self, x: float, z: float) -> None:
        self.tile((x - 4.0, z - 4.0, x + 4.0, z + 4.0), 0.0, CityGround.ASPHALT)

    def build_street(self, x: float, z: float, along: bool) -> None:
        """Adds a street of 72 meters around its middle: a crosswalk and a stop line at each end and dashes between the lanes. Every face takes the corners of the faces beside it, and the faces with many corners on one side fan out from the side that has two."""

        # The street is laid along `u` with its lanes across `v`, and a turn keeps the faces up.
        place = (x, z, along)
        bars = [-4.0, *(edge for bar in CityGround.BARS for edge in bar), 4.0]
        near, far = CityPlan.CROSSWALK
        for side in (-1, 1):
            curb, first, second, before, behind, inner = (side * (40.0 - step) for step in (4.0, near, far, *CityGround.STOP, 9.0))
            lane = 0.4 * side
            self.lay(place, [(curb, 4.0), (curb, -4.0), *((first, bar) for bar in bars)])
            for index, (low, high) in enumerate(pairwise(bars)):
                self.lay(place, [(first, low), (first, high), (second, high), (second, low)], CityGround.PAINT if index % 2 else CityGround.ASPHALT)
            self.lay(place, [(before, lane), *((second, bar) for bar in reversed(bars) if bar <= lane), (before, -4.0)])
            self.lay(place, [(before, lane), *((second, bar) for bar in bars if bar >= lane), (before, 4.0)])
            for low, high in ((-4.0, lane), (lane, 4.0)):
                painted = (low + high) * side > 0
                self.lay(place, [(before, low), (before, high), (behind, high), (behind, low)], CityGround.PAINT if painted else CityGround.ASPHALT)
            self.lay(place, [(behind, lane), (behind, -4.0), (inner, -4.0), (inner, -0.08)])
            self.lay(place, [(behind, lane), (inner, -0.08), (inner, 0.08)])
            self.lay(place, [(behind, lane), (inner, 0.08), (inner, 4.0), (behind, 4.0)])

        marks = [-31.0, *(edge for dash in CityGround.DASHES for edge in dash), 31.0]
        for index, (low, high) in enumerate(pairwise(marks)):
            self.lay(place, [(low, -0.08), (low, 0.08), (high, 0.08), (high, -0.08)], CityGround.PAINT if index % 2 else CityGround.ASPHALT)
        for edge in (-1.0, 1.0):
            self.lay(place, [(-31.0, 4.0 * edge), *((mark, 0.08 * edge) for mark in marks), (31.0, 4.0 * edge)])

    def lay(self, place: tuple, points: list, color: tuple = ASPHALT) -> None:
        """Adds a flat face of a street that faces up, whatever way its corners run, as triangles around its first corner."""
        corners = CityGround.turned(*place, points)
        turns = (first[2] * second[0] - first[0] * second[2] for first, second in zip(corners, corners[1:] + corners[:1], strict=True))
        self.polygon(corners if sum(turns) > 0 else [corners[0], *corners[:0:-1]], color)

    @staticmethod
    def turned(x: float, z: float, along: bool, points: list) -> list:
        """Returns the corners of a face of a street in the city."""
        return [(x + u, 0.0, z + v) if along else (x + v, 0.0, z - u) for u, v in points]

    # The blocks.

    def build_slabs(self) -> None:
        for box, cover, walk in self.slabs():
            hole = CityPlan.POND if box == CityPlan.MEADOW else None
            paths = (149.0, 155.0, 159.0, 165.0) if hole else ()
            pool = (hole[0] - 0.6, hole[0], hole[2], hole[2] + 0.6, hole[1] - 0.6, hole[1], hole[3], hole[3] + 0.6) if hole else ()
            rim = (0.3, 4.0) if walk else (0.5, 5.0)
            half_x, half_z = CityPlan.GARDEN
            middle_x, middle_z = CityGround.middle(box)
            garden = (middle_x - half_x, middle_x + half_x, middle_z - half_z, middle_z + half_z) if cover == "yard" else ()
            xs = CityGround.cuts(box[0], box[2], 8.0, (*(box[0] + step for step in rim), *(box[2] - step for step in rim), *paths[2:], *pool[:4], *garden[:2]))
            zs = CityGround.cuts(box[1], box[3], 8.0, (*(box[1] + step for step in rim), *(box[3] - step for step in rim), *paths[:2], *pool[4:], *garden[2:]))
            self.tiles(xs, zs, CityPlan.CURB, lambda x, z, slab=(box, cover, walk): CityGround.look(slab, x, z))
            self.walls(box, (CityPlan.CURB,) * 4, -0.3 if walk else CityPlan.FLOOR, CityGround.CURB if walk else CityGround.WALL)

    @staticmethod
    def look(slab: tuple, x: float, z: float) -> tuple | None:
        """Returns the color of a place of a slab, or nothing where the pond opens it."""
        (x0, z0, x1, z1), cover, walk = slab
        edge = min(x - x0, x1 - x, z - z0, z1 - z)
        if edge < (0.3 if walk else 0.5):
            return CityGround.CURB
        turn = (math.floor(x / 8.0) + math.floor(z / 8.0)) % 2
        if walk and edge < 4.0:
            return CityGround.COVERS["walk"][turn]
        if (x0, z0, x1, z1) == CityPlan.MEADOW:
            px0, pz0, px1, pz1 = CityPlan.POND
            if px0 < x < px1 and pz0 < z < pz1:
                return None
            if px0 - 0.6 < x < px1 + 0.6 and pz0 - 0.6 < z < pz1 + 0.6:
                return CityGround.CURB
            if 149.0 < z < 155.0 or 159.0 < x < 165.0:
                return CityGround.PATH
        elif cover == "yard" and walk and CityGround.in_garden((x0 + x1) / 2 - x, (z0 + z1) / 2 - z):
            cover = "grass"
        elif not walk and cover != "sand" and max(abs(x), abs(z)) > CityPlan.LAND - 5.0:
            cover = "walk"
        return CityGround.COVERS[cover][math.floor(x / 8.0) % 2 if cover == "grass" else turn]

    @staticmethod
    def in_garden(x: float, z: float) -> bool:
        """Returns whether a place, from the middle of a block with a yard, is in the garden of the yard."""
        half_x, half_z = CityPlan.GARDEN
        return abs(x) < half_x and abs(z) < half_z

    def build_pond(self) -> None:
        """Adds the walls and the floor of the pond, which face its water."""
        x0, z0, x1, z1 = CityPlan.POND
        self.tiles(CityGround.cuts(x0, x1, 8.0), CityGround.cuts(z0, z1, 8.0), CityPlan.POND_FLOOR, lambda x, z: CityGround.COVERS["sand"][1])
        for start, end in (((x0, z0), (x1, z0)), ((x1, z0), (x1, z1)), ((x1, z1), (x0, z1)), ((x0, z1), (x0, z0))):
            face = [(*start, CityPlan.POND_FLOOR), (*end, CityPlan.POND_FLOOR), (*end, CityPlan.CURB), (*start, CityPlan.CURB)]
            self.polygon([(x, y, z) for x, z, y in face], CityGround.WALL)

    def build_slopes(self) -> None:
        for box, axis, low, high, cover in [*self.slopes(), *self.ramps()]:
            steps = max(1, round((box[2] - box[0] if axis == "x" else box[3] - box[1]) / 5.0))
            for step in range(steps):
                self.build_slope(box, axis, low, high, (step / steps, (step + 1) / steps), CityGround.COVERS[cover][step % 2])

    def build_slope(self, box: tuple, axis: str, low: float, high: float, part: tuple, color: tuple) -> None:
        """Adds the share `part` of a slope with its sides, down to the floor of the sea."""
        x0, z0, x1, z1 = box
        near, far = (low + (high - low) * share for share in part)
        if axis == "x":
            x0, x1 = (x0 + (x1 - x0) * share for share in part)
            tops = (near, near, far, far)
        else:
            z0, z1 = (z0 + (z1 - z0) * share for share in part)
            tops = (near, far, far, near)
        self.polygon([(x0, tops[0], z0), (x0, tops[1], z1), (x1, tops[2], z1), (x1, tops[3], z0)], color)
        self.walls((x0, z0, x1, z1), tops, CityPlan.FLOOR, CityGround.WALL)

    def build_hills(self, rings: int, segments: int) -> None:
        """Adds the tops of the balls that the hills are, down to the meadow."""
        paint, lists = ColorMesh.two_tone((0.56, 0.81, 0.40), CityGround.HILL, 0.93), self.mesh.lists("paint")
        for x, z, rise, radius in CityPlan.HILLS:
            if not self.holds(x, z):
                continue
            first, reach = len(lists["positions"]), math.acos((radius - rise) / radius)
            for ring in range(rings + 1):
                for segment in range(segments + 1):
                    tilt, turn = reach * ring / rings, math.tau * segment / segments
                    normal = (math.sin(tilt) * math.sin(turn), math.cos(tilt), math.sin(tilt) * math.cos(turn))
                    self.mesh.vertex(lists, (x + radius * normal[0], CityPlan.CURB + rise - radius + radius * normal[1], z + radius * normal[2]), normal, paint)
            for ring in range(rings):
                for segment in range(segments):
                    a = first + ring * (segments + 1) + segment
                    b = a + segments + 1
                    ColorMesh.triangle(lists, (a, b, b + 1))
                    ColorMesh.triangle(lists, (a, b + 1, a + 1))

    def build_parapets(self) -> None:
        for box in self.parapets():
            top = CityPlan.CURB + 0.9
            self.tile(box, top, CityGround.CURB)
            self.walls(box, (top,) * 4, CityPlan.CURB, CityGround.COVERS["square"][0])

    def near(self) -> ColorMesh:
        """Returns the ground as the player sees it up close."""
        self.build_streets()
        self.build_slabs()
        self.build_slopes()
        if self.district == "park":
            self.build_pond()
        self.build_hills(20, 40)
        self.build_parapets()
        return self.mesh

    def far(self) -> ColorMesh:
        """Returns the ground as it looks from afar, all of its flat parts in one plane."""
        sign_x, sign_z = CityPlan.DISTRICTS[self.district]
        slabs = self.slabs()
        spans = ([0.0, 244.0] if sign_x > 0 else [-244.0, 0.0], [0.0, 244.0] if sign_z > 0 else [-244.0, 0.0])
        lines = [{*span} for span in spans]
        for (x0, z0, x1, z1), cover, walk in slabs:
            if walk:
                lines[0] |= {x0, x0 + 4.0, x1 - 4.0, x1}
                lines[1] |= {z0, z0 + 4.0, z1 - 4.0, z1}
            if walk and cover == "yard":
                half_x, half_z = CityPlan.GARDEN
                lines[0] |= {(x0 + x1) / 2 - half_x, (x0 + x1) / 2 + half_x}
                lines[1] |= {(z0 + z1) / 2 - half_z, (z0 + z1) / 2 + half_z}
        if self.district == "park":
            x0, z0, x1, z1 = CityPlan.POND
            lines[0] |= {x0, x1, 159.0, 165.0}
            lines[1] |= {z0, z1, 149.0, 155.0}
        self.tiles(sorted(lines[0]), sorted(lines[1]), CityPlan.CURB, lambda x, z: CityGround.far_look(slabs, x, z))
        for box, cover, walk in slabs:
            if not walk:
                self.tile(box, CityPlan.CURB, CityGround.COVERS[cover][0])
                self.walls(box, (CityPlan.CURB,) * 4, CityPlan.FLOOR, CityGround.WALL)
        for box, axis, low, high, cover in self.slopes():
            if CityPlan.POND_FLOOR not in (low, high):
                self.build_slope(box, axis, low, high, (0.0, 1.0), CityGround.COVERS[cover][0])
        self.build_hills(6, 12)
        return self.mesh

    @staticmethod
    def far_look(slabs: list, x: float, z: float) -> tuple:
        for (x0, z0, x1, z1), cover, walk in slabs:
            if walk and x0 < x < x1 and z0 < z < z1:
                return CityGround.look(((x0, z0, x1, z1), cover, walk), x, z) or CityGround.WATER
        return CityGround.ASPHALT

    # The solid shapes.

    @staticmethod
    def around(outer: tuple, hole: tuple) -> list:
        """Returns the four boxes that fill a box around a hole."""
        x0, z0, x1, z1 = outer
        hx0, hz0, hx1, hz1 = hole
        return [(x0, z0, x1, hz0), (x0, hz1, x1, z1), (x0, hz0, hx0, hz1), (hx1, hz0, x1, hz1)]

    @staticmethod
    def body(box: tuple, top: float, bottom: float) -> dict:
        """Returns a static box between two heights."""
        x, z = CityGround.middle(box)
        return {"shape": "box", "size": (box[2] - box[0], top - bottom, box[3] - box[1]), "position": (x, (top + bottom) / 2, z)}

    @staticmethod
    def slope_body(box: tuple, axis: str, low: float, high: float) -> dict:
        """Returns the static box, 1 meter thick, whose upper side is a slope."""
        x, z = CityGround.middle(box)
        run = box[2] - box[0] if axis == "x" else box[3] - box[1]
        length, angle = math.hypot(run, high - low), math.atan2(high - low, run)
        middle, down = (low + high) / 2, (0.5 * math.sin(angle), 0.5 * math.cos(angle))
        if axis == "x":
            size, place, turn = (length, 1.0, box[3] - box[1]), (x + down[0], middle - down[1], z), (0.0, 0.0, math.sin(angle / 2), math.cos(angle / 2))
        else:
            size, place, turn = (box[2] - box[0], 1.0, length), (x, middle - down[1], z + down[0]), (-math.sin(angle / 2), 0.0, 0.0, math.cos(angle / 2))
        return {"shape": "box", "size": size, "position": place, "rotation": turn}

    def bodies(self) -> list:
        """Returns the static shapes of the ground of the district, with the floor of the sea around it."""
        sign_x, sign_z = CityPlan.DISTRICTS[self.district]
        land = (min(0.0, math.copysign(244.0, sign_x)), min(0.0, math.copysign(244.0, sign_z)), max(0.0, math.copysign(244.0, sign_x)), max(0.0, math.copysign(244.0, sign_z)))
        park = self.district == "park"
        bodies = [CityGround.body(box, 0.0, -1.0) for box in (CityGround.around(land, CityPlan.MEADOW) if park else [land])]
        for box, _, walk in self.slabs():
            parts = CityGround.around(box, CityPlan.POND) if box == CityPlan.MEADOW else [box]
            bottom = CityPlan.POND_FLOOR - 0.5 if box == CityPlan.MEADOW else -0.5 if walk else CityPlan.FLOOR
            bodies += [CityGround.body(part, CityPlan.CURB, bottom) for part in parts]
        bodies += [CityGround.slope_body(*slope[:4]) for slope in [*self.slopes(), *self.ramps()]]
        bodies += [CityGround.body(box, CityPlan.CURB + 0.9, CityPlan.CURB) for box in self.parapets()]
        if park:
            bodies.append(CityGround.body(CityPlan.POND, CityPlan.POND_FLOOR, CityPlan.POND_FLOOR - 0.5))
        for x, z, rise, radius in CityPlan.HILLS:
            if self.holds(x, z):
                bodies.append({"shape": "sphere", "size": (2 * radius,) * 3, "position": (x, CityPlan.CURB + rise - radius, z)})
        edge = 420.0
        floor = (min(0.0, math.copysign(edge, sign_x)), min(0.0, math.copysign(edge, sign_z)), max(0.0, math.copysign(edge, sign_x)), max(0.0, math.copysign(edge, sign_z)))
        return [*bodies, CityGround.body(floor, CityPlan.FLOOR, CityPlan.FLOOR - 1.0)]
