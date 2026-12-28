import json
import math
import random
from pathlib import Path

import numpy
from course_plans import CoursePlans
from island import Island
from low_poly import LowPoly
from route import Route
from track import Track

from haylen_art.color_mesh import ColorMesh
from haylen_art.gltf_builder import GltfBuilder
from haylen_art.mesh_shape import MeshShape
from haylen_art.png_image import Image


class CourseBuilder:
    """Turns the plan of a course into its three files: the model that people see, the surfaces that the marble and the camera touch, and the data that the game reads."""

    # A link begins and ends a little inside the rims of the islands that it joins, and a gutter ends a little over the ground.
    INSIDE = 0.93
    LEDGE = 0.12

    # The top of a bridge or a deck lies this far over the turf, and reaches it within these meters of its ends.
    LIFT = 0.05
    EASE = 0.7

    # The path is this wide, what grows keeps this far from it, and the tall trees stay out of the way of the camera.
    PATH = 1.35
    CLEAR = 1.0
    TALL = 2.6

    # The camera flies this far behind the marble and looks at the way this far ahead, and a crown keeps this far from its flight.
    ARM = 6.8
    AHEAD = 7.0
    VIEW = 3.1

    def __init__(self, name: str) -> None:
        self.name = name
        self.plan = CoursePlans.COURSES[name]
        self.chance = random.Random(name)
        self.parts = self.plan["parts"]
        self.islands = {index: part for index, part in enumerate(self.parts) if isinstance(part, Island)}
        self.track = ColorMesh()
        self.solids = {"ground": [], "ice": [], "crowns": []}
        self.props = {}
        self.route = self.lay_way()
        self.flight = self.lay_flight()

    # The way runs level over the islands and slopes between them.

    def lay_way(self) -> Route:
        flat = Route.through([(x, 0.0, z) for x, z in self.plan["way"]])
        self.spans = {}
        cursor = 0
        for index, island in self.islands.items():
            inside = [step for step in range(cursor, len(flat.points)) if island.share(flat.points[step][0], flat.points[step][2]) < CourseBuilder.INSIDE]
            first = inside[0]
            last = first
            while last + 1 < len(flat.points) and island.share(flat.points[last + 1][0], flat.points[last + 1][2]) < CourseBuilder.INSIDE:
                last += 1
            self.spans[index] = (first, last)
            cursor = last + 1
        for index in range(1, len(self.parts), 2):
            self.spans[index] = (self.spans[index - 1][1], self.spans[index + 1][0])

        heights = [self.islands[0].center[1]] * len(flat.points)
        for index, (first, last) in self.spans.items():
            for step in range(first, last + 1):
                heights[step] = self.level(index, (step - first) / max(last - first, 1)) + self.lift(index, min(step - first, last - step) * Route.STEP)
        for step in range(self.spans[len(self.parts) - 1][1], len(flat.points)):
            heights[step] = self.islands[len(self.parts) - 1].center[1]

        return Route([(x, height, z) for (x, _, z), height in zip(flat.points, heights, strict=True)])

    def lay_flight(self) -> list:
        """Returns the points that the camera passes over as it follows the marble through the course."""
        flight = []
        for step in range(round(self.route.length())):
            near, far = self.route.point(step), self.route.point(min(step + CourseBuilder.AHEAD, self.route.length()))
            flat = math.hypot(far[0] - near[0], far[2] - near[2])
            if flat > 0.5:
                flight.append(tuple(near[axis] - (far[axis] - near[axis]) / flat * CourseBuilder.ARM * (axis != 1) for axis in range(3)))
        return flight

    def in_flight(self, x: float, y: float, z: float) -> bool:
        """Returns whether a crown over a point would fill the view of the camera."""
        return any(math.hypot(x - eye[0], z - eye[2]) < CourseBuilder.VIEW and abs(y - eye[1]) < 6 for eye in self.flight)

    def level(self, index: int, share: float) -> float:
        """Returns the height of a part of the way, which leaves and reaches an island without an edge."""
        if index in self.islands:
            return self.islands[index].center[1]
        low, high = self.islands[index - 1].center[1], self.islands[index + 1].center[1]
        if self.parts[index]["kind"] == "gutter":
            high += CourseBuilder.LEDGE
        soft = 0.12
        slope = 1 / (1 - soft)
        if share < soft:
            eased = slope * share * share / (2 * soft)
        elif share > 1 - soft:
            eased = 1 - slope * (1 - share) ** 2 / (2 * soft)
        else:
            eased = slope * (share - soft / 2)
        return low + (high - low) * eased

    def lift(self, index: int, inside: float) -> float:
        """Returns how far a bridge lies over the ground at some meters from its nearer end, so no plank fights with the path for a pixel."""
        if index in self.islands or self.parts[index]["kind"] != "bridge":
            return 0.0
        return CourseBuilder.LIFT * min(inside / CourseBuilder.EASE, 1.0)

    def along(self, index: int, share: float) -> float:
        """Returns the meters of the way at a share of a part."""
        first, last = self.spans[index]
        return self.route.lengths[first] + (self.route.lengths[last] - self.route.lengths[first]) * share

    # What the marble rolls on.

    def lay_links(self) -> list:
        decks = []
        for index in range(1, len(self.parts), 2):
            link = self.parts[index]
            first, last = self.spans[index]
            points = self.route.points[first : last + 1]
            if link["kind"] == "bridge":
                Track.bridge(self.track, self.solids["ground"], points, link["width"], link["rails"], index)
            elif link["kind"] == "gutter":
                Track.gutter(self.track, self.solids["ground"], points)
            else:
                decks.append(self.lay_deck(link, index))
        return decks

    def lay_deck(self, link: dict, index: int) -> dict:
        """Returns the deck of a gap, which slides over the round rims of both islands at the ends of its way, so the marble rolls on and off over level ground."""
        near, far = self.islands[index - 1], self.islands[index + 1]
        points = self.route.points[self.spans[index][0] : self.spans[index][1] + 1]
        start = next(point for point in points if near.share(point[0], point[2]) > 1.0 - Island.RIM / near.radius)
        end = next(point for point in reversed(points) if far.share(point[0], point[2]) > 1.0 - Island.RIM / far.radius)
        flat = math.hypot(end[0] - start[0], end[2] - start[2])
        ahead = ((end[0] - start[0]) / flat, (end[2] - start[2]) / flat)
        half = link["size"][1] / 2
        first = (start[0] + ahead[0] * half, near.center[1] + CourseBuilder.LIFT, start[2] + ahead[1] * half)
        second = (end[0] - ahead[0] * half, far.center[1] + CourseBuilder.LIFT, end[2] - ahead[1] * half)
        return {"from": self.short(first), "to": self.short(second), "size": link["size"], "yaw": round(math.atan2(-ahead[0], -ahead[1]), 3), "period": link["period"]}

    # The picture of the path: how far each point lies from its edge, between these meters, in steps too small to see.
    PICTURE = 384
    NEAR = -1.5
    FAR = 4.0
    MARGIN = 8.0

    def paint_path(self) -> tuple:
        """Returns the picture that the shader of the ground reads the path from, with the area that it covers, so an island needs no triangles for its path."""
        walked = [point for index in self.islands for point in self.route.points[max(self.spans[index][0] - 8, 0) : self.spans[index][1] + 9]]
        walked.extend(self.route.points[self.spans[max(self.islands)][1] :])
        places = numpy.array([(point[0], point[2]) for point in walked])
        low = places.min(axis=0) - CourseBuilder.MARGIN
        size = places.max(axis=0) + CourseBuilder.MARGIN - low

        steps = (numpy.arange(CourseBuilder.PICTURE) + 0.5) / CourseBuilder.PICTURE
        pixels = numpy.full((CourseBuilder.PICTURE, CourseBuilder.PICTURE, 4), 255, numpy.uint8)
        across = low[0] + steps[:, None] * size[0] - places[None, :, 0]
        for row, down in enumerate(steps):
            along = low[1] + down * size[1] - places[None, :, 1]
            away = numpy.sqrt((across**2 + along**2).min(axis=1)) - CourseBuilder.PATH
            shade = (away - CourseBuilder.NEAR) / (CourseBuilder.FAR - CourseBuilder.NEAR) * 255
            pixels[row, :, :3] = numpy.rint(shade.clip(0, 255)).astype(numpy.uint8)[:, None]
        return Image(CourseBuilder.PICTURE, CourseBuilder.PICTURE, bytearray(pixels.tobytes())), [round(float(value), 3) for value in (*low, *size)]

    def lay_islands(self) -> dict:
        meshes = {}
        for index, island in self.islands.items():
            mesh = island.build()
            meshes[f"island-{index}"] = ("ice" if island.ice else "ground", mesh)
            solid = self.solids["ice" if island.ice else "ground"]
            for corner in range(0, len(mesh["indices"]), 3):
                corners = mesh["indices"][corner : corner + 3]
                if max(mesh["uvs"][index][1] for index in corners) < 1.5:
                    solid.append(tuple(mesh["positions"][index] for index in corners))
        return meshes

    def lay_islets(self) -> dict:
        """Returns a small island under each fan that stands beside a bridge."""
        meshes = {}
        for number, (index, share, side, _) in enumerate(self.plan["fans"]):
            if index in self.islands:
                continue
            x, y, z = self.route.beside(self.along(index, share), side)
            islet = Island((x, y, z), 1.25, 300 + number)
            meshes[f"islet-{number}"] = ("ground", islet.build())
        return meshes

    # What stands on the islands. Each place holds the point, the turn and the scale.

    def plant(self, kind: str, point: tuple, scale: float, yaw: float | None = None, solid: bool = True) -> None:
        turn = self.chance.uniform(0, math.tau) if yaw is None else yaw
        self.props.setdefault(kind, []).append([*self.short(point), round(turn, 2), round(scale, 2)])
        if not solid:
            return
        if kind in CoursePlans.CROWNS:
            height, wide, trunk = (value * scale for value in CoursePlans.CROWNS[kind])
            self.stand(self.solids["ground"], point, trunk, height)
            self.ball(self.solids["crowns"], (point[0], point[1] + height, point[2]), wide)
        elif kind in CoursePlans.ROUND:
            self.stand(self.solids["ground"], point, CoursePlans.ROUND[kind] * scale, 0.9 * scale)

    @staticmethod
    def triangles(solid: list, mesh: dict) -> None:
        indices = mesh["indices"]
        solid.extend(tuple(mesh["positions"][corner] for corner in indices[first : first + 3]) for first in range(0, len(indices), 3))

    @staticmethod
    def stand(solid: list, point: tuple, radius: float, height: float) -> None:
        CourseBuilder.triangles(solid, MeshShape.place(MeshShape.cylinder(radius, height + 0.3, 8), (point[0], point[1] - 0.3, point[2])))

    @staticmethod
    def ball(solid: list, center: tuple, radius: float) -> None:
        CourseBuilder.triangles(solid, MeshShape.place(MeshShape.sphere(radius, 5, 8), center))

    def scatter(self) -> None:
        taken = self.stand_landmarks()
        trees = [plant for plant in self.plan["plants"] if plant[0] in CoursePlans.CROWNS]
        others = [plant for plant in self.plan["plants"] if plant[0] not in CoursePlans.CROWNS]
        for index, island in self.islands.items():
            area = island.radius * island.radius
            self.grow(index, island, trees, round(area * 0.09), taken)
            self.grow(index, island, others, round(area * 0.36), taken)
            if not island.ice:
                self.sow(island, taken)

    def grow(self, index: int, island: Island, plants: list, wanted: int, taken: list) -> None:
        """Plants up to the wanted count of an island at random places that keep clear of the way and of what stands there."""
        weights = [weight for _, weight, _ in plants]
        for _ in range(wanted * 40):
            kind, _, gap = self.chance.choices(plants, weights)[0]
            x, z = self.spot(island)
            room = self.route.distance(x, z)
            tall = kind in CoursePlans.CROWNS
            if room < CourseBuilder.PATH + (CourseBuilder.TALL if tall else CourseBuilder.CLEAR) or island.share(x, z) > (0.84 if tall else 0.88):
                continue
            if any(math.hypot(x - other_x, z - other_z) < gap + other_gap for other_x, other_z, other_gap in taken) or self.blocks(index, x, z, 1.6):
                continue
            if tall and self.in_flight(x, island.center[1], z):
                continue

            taken.append((x, z, gap))
            self.plant(kind, (x, island.center[1] - 0.03, z), self.chance.uniform(0.82, 1.18))
            wanted -= 1
            if wanted <= 0:
                return

    def stand_landmarks(self) -> list:
        """Places the buildings beside the way and returns what the plants keep clear of."""
        taken = []
        for kind, index, side, share in self.plan["landmarks"]:
            along = self.along(index, share)
            x, y, z = self.route.beside(along, side)
            turn = self.route.yaw(along) + (math.pi / 2 if side < 0 else -math.pi / 2)
            scale = 1.0 if kind == "cottage" else 1.15
            self.plant(kind, (x, y - 0.02, z), scale, turn)
            self.stand(self.solids["ground"], (x, y, z), 1.55 * scale, 3.0)
            taken.append((x, z, 2.1))
        return taken

    def sow(self, island: Island, taken: list) -> None:
        """Sows tufts of grass over the ground beside the path."""
        for _ in range(round(island.radius * island.radius * 2.4)):
            x, z = self.spot(island)
            if self.route.distance(x, z) > CourseBuilder.PATH + 0.25 and island.share(x, z) < 0.93 and all(math.hypot(x - other_x, z - other_z) > gap * 0.45 for other_x, other_z, gap in taken):
                self.plant("tuft", (x, island.center[1] - 0.02, z), self.chance.uniform(0.7, 1.25))

    def spot(self, island: Island) -> tuple:
        reach, angle = island.radius * math.sqrt(self.chance.random()), self.chance.uniform(0, math.tau)
        return island.center[0] + math.cos(angle) * reach, island.center[2] + math.sin(angle) * reach

    def blocks(self, index: int, x: float, z: float, room: float) -> bool:
        """Returns whether a point stands in the way of a bumper or a fan of the island."""
        places = [self.route.beside(self.along(part, share), side) for part, share, side, _ in [*self.plan["bumpers"], *self.plan["fans"]] if part == index]
        return any(math.hypot(x - place[0], z - place[2]) < room for place in places)

    # The islands around the course, which nobody reaches.

    def backdrop(self) -> dict:
        meshes = {}
        placed = []
        for number in range(200):
            if len(placed) == 10:
                break
            base = self.chance.choice(self.route.points)
            angle, away = self.chance.uniform(0, math.tau), self.chance.uniform(24, 62)
            center = (base[0] + math.cos(angle) * away, base[1] + self.chance.uniform(-11, 7), base[2] + math.sin(angle) * away)
            radius = self.chance.uniform(3.0, 7.0)
            if self.route.distance(center[0], center[2]) < radius + 17 or any(math.dist(center, other) < 18 for other in placed):
                continue
            placed.append(center)
            island = Island(center, radius, number + 500)
            meshes[f"backdrop-{len(placed)}"] = ("ground", island.build(0.55))
            self.settle(island)
        return meshes

    def settle(self, island: Island) -> None:
        """Plants trees on an island of the backdrop, around a golden spiral, so they spread evenly."""
        trees = [kind for kind, _, _ in self.plan["plants"] if kind in CoursePlans.CROWNS]
        for step in range(round(island.radius * 1.4)):
            reach, angle = 0.78 * island.radius * math.sqrt((step + 0.5) / (island.radius * 1.4)), step * CoursePlans.GOLDEN
            x, z = island.center[0] + math.cos(angle) * reach, island.center[2] + math.sin(angle) * reach
            self.plant(self.chance.choice(trees), (x, island.center[1] - 0.03, z), self.chance.uniform(0.8, 1.25), solid=False)

    # What the player meets.

    def lay_coins(self) -> list:
        coins = []
        for shape, index, count, size in self.plan["coins"]:
            for step in range(count):
                share = (step + 1) / (count + 1)
                if shape == "ring":
                    middle = self.route.beside(self.along(index, 0.5), 0.0)
                    angle = math.tau * step / count
                    coins.append(self.short((middle[0] + math.cos(angle) * size, middle[1] + 0.62, middle[2] + math.sin(angle) * size)))
                    continue
                side = size * math.sin(math.tau * step / 5) if shape == "wave" else size
                coins.append(self.short(self.route.beside(self.along(index, share), side, 0.62)))
        return coins

    def place(self, index: int, share: float, side: float = 0.0, size: float = 1.0) -> dict:
        along = self.along(index, share)
        return {"position": self.short(self.route.beside(along, side)), "yaw": round(self.route.yaw(along), 3), "scale": size}

    def lay_fan(self, index: int, share: float, side: float, force: float) -> dict:
        """Returns a fan that stands beside the way on a pole of its own and blows across it."""
        along = self.along(index, share)
        turn = self.route.yaw(along) + (math.pi / 2 if side > 0 else -math.pi / 2)
        return {"position": self.short(self.route.beside(along, side)), "yaw": round(turn, 3), "reach": round(abs(side) + 2.6, 2), "force": force}

    @staticmethod
    def short(point: tuple) -> list:
        return [round(value, 3) for value in point]

    def data(self, decks: list, area: list) -> dict:
        last = max(self.islands)
        return {
            "par": self.plan["par"],
            "start": {"position": self.short(self.route.point(1.0)), "yaw": round(self.route.yaw(1.0), 3), "scale": 1.0},
            "gate": self.place(last, 0.72),
            "path": area,
            "way": [self.short(point) for point in self.route.points[::4]],
            "coins": self.lay_coins(),
            "checkpoints": [self.place(index, 0.30) for index in self.plan["checkpoints"]],
            "decks": decks,
            "bumpers": [self.place(*bumper) for bumper in self.plan["bumpers"]],
            "fans": [self.lay_fan(*fan) for fan in self.plan["fans"]],
            "look": self.plan["look"],
            "props": self.props,
        }

    # The files.

    @staticmethod
    def drawn(meshes: dict, track: ColorMesh) -> bytes:
        builder = GltfBuilder()
        roots = [builder.add("nodes", {"name": "track", "mesh": builder.add("meshes", {"name": "track", "primitives": track.primitives(builder)})})]
        for name, (material, mesh) in meshes.items():
            attributes = {
                "POSITION": builder.accessor(mesh["positions"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
                "NORMAL": builder.accessor(mesh["normals"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "TEXCOORD_0": builder.accessor(mesh["uvs"], "float", "VEC2", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
            }
            indices = builder.accessor(mesh["indices"], "unsignedShort" if len(mesh["positions"]) < 65536 else "unsignedInt", "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER)
            primitive = {"attributes": attributes, "indices": indices, "material": CourseBuilder.material(builder, material)}
            roots.append(builder.add("nodes", {"name": name, "mesh": builder.add("meshes", {"name": name, "primitives": [primitive]})}))
        builder.add("scenes", {"nodes": roots})
        builder.document["scene"] = 0
        return builder.glb()

    @staticmethod
    def material(builder: GltfBuilder, name: str) -> int:
        for index, known in enumerate(builder.document.get("materials", [])):
            if known["name"] == name:
                return index
        return builder.add("materials", {"name": name})

    @staticmethod
    def touched(solids: dict) -> bytes:
        builder = GltfBuilder()
        roots = []
        for name, triangles in solids.items():
            if not triangles:
                continue
            places, positions, indices = {}, [], []
            for corner in (corner for triangle in triangles for corner in triangle):
                key = tuple(round(value, 4) for value in corner)
                if key not in places:
                    places[key] = len(positions)
                    positions.append(key)
                indices.append(places[key])
            primitive = {
                "attributes": {"POSITION": builder.accessor(positions, "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER)},
                "indices": builder.accessor(indices, "unsignedInt", "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER),
            }
            roots.append(builder.add("nodes", {"name": name, "mesh": builder.add("meshes", {"name": name, "primitives": [primitive]})}))
        builder.add("scenes", {"nodes": roots})
        builder.document["scene"] = 0
        return builder.glb()

    def write(self, folder: Path) -> None:
        decks = self.lay_links()
        meshes = self.lay_islands() | self.lay_islets()
        self.scatter()
        meshes |= self.backdrop()
        picture, area = self.paint_path()
        picture.write(folder / f"{self.name}-path.png")
        (folder / f"{self.name}.glb").write_bytes(self.drawn(meshes, self.track))
        (folder / f"{self.name}-solid.glb").write_bytes(self.touched(self.solids))
        (folder / f"{self.name}.json").write_text(json.dumps(self.data(decks, area), separators=(",", ":")) + "\n")

        islands = [len(mesh["indices"]) // 3 for name, (_, mesh) in meshes.items() if name.startswith("island")]
        others = sum(len(mesh["indices"]) // 3 for name, (_, mesh) in meshes.items() if not name.startswith("island"))
        print(
            f"{self.name}: {self.route.length():.0f} m, islands of {min(islands)} to {max(islands)} triangles, {LowPoly.count(self.track)} for its links, {others} for the backdrop, {sum(len(places) for places in self.props.values())} props, {len(self.lay_coins())} coins"
        )
