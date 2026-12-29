"""Generates the Haylen Island map as Tiled JSON files that open and edit in Tiled 1.12.

The island shape comes from seeded noise, so the same seed always gives the same map. The tilesets use the images and atlases in `content/world` of the sample. Run it from the repository with `uv run samples/games/tiny-island/tools/generate-island-map.py`.
"""

import argparse
import functools
import heapq
import json
import math
import random
import sys
from pathlib import Path
from typing import ClassVar


class IslandMap:
    """Generates the Haylen Island map and its tilesets from a seed."""

    TILE = 64
    WIDTH = 56
    HEIGHT = 36
    WATER_COLOR = "#2fb3c4"
    WORLD = "../world"
    TERRAIN_COLUMNS = 16
    WHOLE_SHAPE = 15
    TERRAIN_ROWS = 21
    CORNER_MATERIALS = ("sand", "grass", "high", "path", "rock")
    CORNER_NAMES: ClassVar[dict[str, str]] = {"sand": "Sand", "grass": "Grass", "high": "High ground", "path": "Path"}
    SHADOW_ROW = 20
    FOAM_FRAMES = 4
    FOAM_SIZE = 128
    DECORATIONS = ("bush", "bush_flowers", "boulder", "stones", "grass", "flowers", "mushrooms", "shell", "driftwood", "water_rock")
    CLOUDS = ("cloud_1", "cloud_2", "cloud_3")

    class Objects:
        """Numbers the objects of the map the way Tiled does."""

        def __init__(self) -> None:
            self.next_id = 1

        def new(self, **fields) -> dict:
            fields.setdefault("name", "")
            fields.setdefault("type", "")
            fields.update({"id": self.next_id, "rotation": 0, "visible": True})
            fields.setdefault("width", 0)
            fields.setdefault("height", 0)
            self.next_id += 1
            return fields

    @staticmethod
    def smooth(t: float) -> float:
        return t * t * (3 - 2 * t)

    @staticmethod
    def value_noise(width: int, height: int, step: int, rng: random.Random) -> list[list[float]]:
        columns = width // step + 2
        rows = height // step + 2
        lattice = [[rng.random() for _ in range(columns)] for _ in range(rows)]
        field = []
        for y in range(height):
            line = []
            for x in range(width):
                gx, gy = x / step, y / step
                x0, y0 = int(gx), int(gy)
                tx, ty = IslandMap.smooth(gx - x0), IslandMap.smooth(gy - y0)
                top = lattice[y0][x0] * (1 - tx) + lattice[y0][x0 + 1] * tx
                bottom = lattice[y0 + 1][x0] * (1 - tx) + lattice[y0 + 1][x0 + 1] * tx
                line.append(top * (1 - ty) + bottom * ty)
            field.append(line)
        return field

    @staticmethod
    def filled(grid: list[list[bool]], x: int, y: int) -> bool:
        return 0 <= x < IslandMap.WIDTH and 0 <= y < IslandMap.HEIGHT and grid[y][x]

    @staticmethod
    def neighbors(grid: list[list[bool]], x: int, y: int) -> int:
        return sum(1 for dy in (-1, 0, 1) for dx in (-1, 0, 1) if (dx or dy) and IslandMap.filled(grid, x + dx, y + dy))

    @staticmethod
    def largest_region(grid: list[list[bool]], value: bool) -> set[tuple[int, int]]:
        seen: set[tuple[int, int]] = set()
        best: set[tuple[int, int]] = set()
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                if grid[y][x] != value or (x, y) in seen:
                    continue
                region = set()
                stack = [(x, y)]
                seen.add((x, y))
                while stack:
                    cx, cy = stack.pop()
                    region.add((cx, cy))
                    for nx, ny in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
                        if 0 <= nx < IslandMap.WIDTH and 0 <= ny < IslandMap.HEIGHT and grid[ny][nx] == value and (nx, ny) not in seen:
                            seen.add((nx, ny))
                            stack.append((nx, ny))
                if len(region) > len(best):
                    best = region
        return best

    @staticmethod
    def island_mask(rng: random.Random) -> list[list[bool]]:
        noise = IslandMap.value_noise(IslandMap.WIDTH, IslandMap.HEIGHT, 6, rng)
        cx, cy = IslandMap.WIDTH / 2, IslandMap.HEIGHT / 2
        rx, ry = IslandMap.WIDTH * 0.38, IslandMap.HEIGHT * 0.36
        grid = [[math.hypot((x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry) + (noise[y][x] - 0.5) * 0.5 < 1.0 for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]

        # Cellular smoothing rounds the coast, then only the largest island stays and lakes inside it fill in.
        for _ in range(3):
            grid = [[IslandMap.neighbors(grid, x, y) >= 5 or (grid[y][x] and IslandMap.neighbors(grid, x, y) >= 4) for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        land = IslandMap.largest_region(grid, True)
        grid = [[(x, y) in land for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        ocean = IslandMap.largest_region(grid, False)
        grid = [[(x, y) not in ocean for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                if x < 4 or y < 3 or x >= IslandMap.WIDTH - 4 or y >= IslandMap.HEIGHT - 3:
                    grid[y][x] = False
        return grid

    @staticmethod
    def plateau_mask(land: list[list[bool]], rng: random.Random) -> list[list[bool]]:
        """Raises a plateau in the north east, far enough from the coast that its cliff always stands on grass."""
        cx, cy = IslandMap.WIDTH * 0.66, IslandMap.HEIGHT * 0.34
        noise = IslandMap.value_noise(IslandMap.WIDTH, IslandMap.HEIGHT, 3, rng)
        grid = [[False] * IslandMap.WIDTH for _ in range(IslandMap.HEIGHT)]
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                inside = math.hypot((x + 0.5 - cx) / 6.0, (y + 0.5 - cy) / 3.5) + (noise[y][x] - 0.5) * 0.4 < 1.0
                surrounded = all(IslandMap.filled(land, x + dx, y + dy) for dy in range(-3, 5) for dx in range(-3, 4))
                grid[y][x] = inside and surrounded
        for _ in range(2):
            grid = [[grid[y][x] and IslandMap.neighbors(grid, x, y) >= 4 for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        region = IslandMap.largest_region(grid, True)

        # Every column hangs down to the lowest row, so the cliff along the south side runs straight.
        bottom = max(y for _, y in region)
        for x in {x for x, _ in region}:
            top = min(y for column, y in region if column == x)
            region |= {(x, y) for y in range(top, bottom + 1)}
        return [[(x, y) in region for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]

    @staticmethod
    def corner_shape(grid: list[list[bool]], x: int, y: int) -> int:
        """Returns the corner tile shape of the tile between the cells (x, y) and (x + 1, y + 1), one bit per corner cell."""
        return int(IslandMap.filled(grid, x, y)) | int(IslandMap.filled(grid, x + 1, y)) << 1 | int(IslandMap.filled(grid, x, y + 1)) << 2 | int(IslandMap.filled(grid, x + 1, y + 1)) << 3

    @staticmethod
    def corner_layer(grid: list[list[bool]], material: str, firstgid: int, rows_down: int = 0, above: list[list[bool]] | None = None) -> list[int]:
        """Fills a layer that sits half a tile right and down, where every tile takes the four cells around its corners. The texture repeats every two tiles, so the tile picks the copy of the row it shows on, `rows_down` rows below its cell. A tile that a whole tile of the grid `above` hides stays out, since a phone pays for every pixel that a layer covers, also for those that nobody sees."""
        base = IslandMap.CORNER_MATERIALS.index(material) * 4
        data = [0] * (IslandMap.WIDTH * IslandMap.HEIGHT)
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                shape = IslandMap.corner_shape(grid, x, y)
                hidden = above is not None and IslandMap.corner_shape(above, x, y) == IslandMap.WHOLE_SHAPE
                if shape and not hidden:
                    row = base + (x % 2) + ((y + rows_down) % 2) * 2
                    data[y * IslandMap.WIDTH + x] = firstgid + row * IslandMap.TERRAIN_COLUMNS + shape
        return data

    @staticmethod
    def shadow_layer(grid: list[list[bool]], firstgid: int) -> list[int]:
        data = [0] * (IslandMap.WIDTH * IslandMap.HEIGHT)
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                shape = IslandMap.corner_shape(grid, x, y)
                if shape:
                    data[y * IslandMap.WIDTH + x] = firstgid + IslandMap.SHADOW_ROW * IslandMap.TERRAIN_COLUMNS + shape
        return data

    @staticmethod
    def corner_wang_set(material: str) -> dict:
        base = IslandMap.CORNER_MATERIALS.index(material) * 4
        tiles = []
        for variant in range(4):
            for shape in range(1, 16):
                northwest, northeast, southwest, southeast = shape & 1, shape >> 1 & 1, shape >> 2 & 1, shape >> 3 & 1
                tiles.append({"tileid": (base + variant) * IslandMap.TERRAIN_COLUMNS + shape, "wangid": [0, northeast, 0, southeast, 0, southwest, 0, northwest]})
        name = IslandMap.CORNER_NAMES[material]
        return {"name": name, "type": "corner", "tile": base * IslandMap.TERRAIN_COLUMNS + 15, "colors": [{"name": name, "color": "#ff7cb342", "tile": -1, "probability": 1}], "wangtiles": tiles}

    @staticmethod
    def merged_rectangles(blocked: list[list[bool]]) -> list[tuple[int, int, int, int]]:
        """Covers the blocked cells with few rectangles: row runs first, then runs that repeat on the next row grow down."""
        open_runs: dict[tuple[int, int], list[int]] = {}
        finished = []
        for y in range(IslandMap.HEIGHT + 1):
            runs = set()
            if y < IslandMap.HEIGHT:
                x = 0
                while x < IslandMap.WIDTH:
                    if blocked[y][x]:
                        start = x
                        while x < IslandMap.WIDTH and blocked[y][x]:
                            x += 1
                        runs.add((start, x))
                    else:
                        x += 1
            for run in list(open_runs):
                if run not in runs:
                    top, height = open_runs.pop(run)
                    finished.append((run[0], top, run[1] - run[0], height))
            for run in runs:
                if run in open_runs:
                    open_runs[run][1] += 1
                else:
                    open_runs[run] = [y, 1]
        return sorted(finished, key=lambda rect: (rect[1], rect[0]))

    @staticmethod
    def trail(walkable: list[list[bool]], start: tuple[int, int], goal: tuple[int, int], rng: random.Random) -> list[tuple[int, int]]:
        """Finds a winding way between two cells, with random step costs so paths never run perfectly straight."""
        costs = {(x, y): 1 + rng.random() * 2.5 for y in range(IslandMap.HEIGHT) for x in range(IslandMap.WIDTH)}
        frontier = [(0.0, start)]
        came = {start: start}
        spent = {start: 0.0}
        while frontier:
            _, cell = heapq.heappop(frontier)
            if cell == goal:
                break
            x, y = cell
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if not IslandMap.filled(walkable, nx, ny):
                    continue
                cost = spent[cell] + costs[(nx, ny)]
                if (nx, ny) not in spent or cost < spent[(nx, ny)]:
                    spent[(nx, ny)] = cost
                    came[(nx, ny)] = cell
                    heapq.heappush(frontier, (cost + abs(goal[0] - nx) + abs(goal[1] - ny), (nx, ny)))
        cells = []
        cell = goal
        while cell != start:
            cells.append(cell)
            cell = came[cell]
        return [*cells, start]

    @staticmethod
    def atlas_frames(package: Path, name: str) -> tuple[dict, dict]:
        document = json.loads((package / "content" / "world" / f"{name}.json").read_text(encoding="utf-8"))
        return document["frames"], document["meta"]["size"]

    @staticmethod
    def tilesets(package: Path) -> dict[str, dict]:
        terrain = {
            "type": "tileset",
            "version": "1.10",
            "tiledversion": "1.12.2",
            "name": "terrain",
            "image": f"{IslandMap.WORLD}/terrain.png",
            "imagewidth": IslandMap.TERRAIN_COLUMNS * IslandMap.TILE,
            "imageheight": IslandMap.TERRAIN_ROWS * IslandMap.TILE,
            "tilewidth": IslandMap.TILE,
            "tileheight": IslandMap.TILE,
            "tilecount": IslandMap.TERRAIN_COLUMNS * IslandMap.TERRAIN_ROWS,
            "columns": IslandMap.TERRAIN_COLUMNS,
            "margin": 0,
            "spacing": 0,
            "wangsets": [IslandMap.corner_wang_set(material) for material in IslandMap.CORNER_NAMES],
        }
        foam = {
            "type": "tileset",
            "version": "1.10",
            "tiledversion": "1.12.2",
            "name": "foam",
            "image": f"{IslandMap.WORLD}/foam.png",
            "imagewidth": IslandMap.FOAM_SIZE * IslandMap.FOAM_FRAMES,
            "imageheight": IslandMap.FOAM_SIZE,
            "tilewidth": IslandMap.FOAM_SIZE,
            "tileheight": IslandMap.FOAM_SIZE,
            "tilecount": IslandMap.FOAM_FRAMES,
            "columns": IslandMap.FOAM_FRAMES,
            "margin": 0,
            "spacing": 0,
            "tileoffset": {"x": -(IslandMap.FOAM_SIZE - IslandMap.TILE) // 2, "y": (IslandMap.FOAM_SIZE - IslandMap.TILE) // 2},
            "tiles": [{"id": 0, "animation": [{"tileid": index, "duration": 260} for index in range(IslandMap.FOAM_FRAMES)]}],
        }

        tiles = []
        for atlas, names in (("props", IslandMap.DECORATIONS), ("clouds", IslandMap.CLOUDS)):
            frames, size = IslandMap.atlas_frames(package, atlas)
            for name in names:
                rect = frames[name]["frame"]
                tiles.append(
                    {
                        "id": len(tiles),
                        "type": name,
                        "image": f"{IslandMap.WORLD}/{atlas}.png",
                        "imagewidth": size["w"],
                        "imageheight": size["h"],
                        "x": rect["x"],
                        "y": rect["y"],
                        "width": rect["w"],
                        "height": rect["h"],
                    }
                )
        decorations = {
            "type": "tileset",
            "version": "1.10",
            "tiledversion": "1.12.2",
            "name": "decorations",
            "tilewidth": max(tile["width"] for tile in tiles),
            "tileheight": max(tile["height"] for tile in tiles),
            "tilecount": len(tiles),
            "columns": 0,
            "margin": 0,
            "spacing": 0,
            "objectalignment": "bottom",
            "grid": {"orientation": "orthogonal", "width": 1, "height": 1},
            "tiles": tiles,
        }
        return {"terrain.tsj": terrain, "foam.tsj": foam, "decorations.tsj": decorations}

    @staticmethod
    def bearing_gap(center: tuple[int, int], cell: tuple[int, int], angle: float) -> float:
        """Returns how far the bearing of a cell from the center turns away from an angle."""
        difference = math.atan2(cell[1] - center[1], cell[0] - center[0]) - angle
        return abs(math.atan2(math.sin(difference), math.cos(difference)))

    @staticmethod
    def decoration(objects: IslandMap.Objects, frames: dict, clouds_frames: dict, first_gid: int, name: str, x: float, y: float) -> dict:
        """Places a decoration or a cloud of the decorations tileset with the size of its frame."""
        index = IslandMap.DECORATIONS.index(name) if name in IslandMap.DECORATIONS else len(IslandMap.DECORATIONS) + IslandMap.CLOUDS.index(name)
        rect = (frames.get(name) or clouds_frames[name])["frame"]
        kind = "cloud" if name in IslandMap.CLOUDS else "decoration"
        return objects.new(type=kind, gid=first_gid + index, x=x, y=y, width=rect["w"], height=rect["h"])

    @staticmethod
    def tile_layer(layer_id: int, name: str, data: list[int], offset: tuple[int, int] | None = None) -> dict:
        layer = {"id": layer_id, "name": name, "type": "tilelayer", "x": 0, "y": 0, "width": IslandMap.WIDTH, "height": IslandMap.HEIGHT, "opacity": 1, "visible": True, "data": data}
        if offset:
            layer["offsetx"], layer["offsety"] = offset
        layer["properties"] = [{"name": "collision", "type": "bool", "value": False}]
        return layer

    @staticmethod
    def object_layer(layer_id: int, name: str, objects: list[dict], **extra) -> dict:
        return {"id": layer_id, "name": name, "type": "objectgroup", "x": 0, "y": 0, "opacity": 1, "visible": True, "draworder": "topdown", "objects": objects, **extra}

    @staticmethod
    def build_map(seed: int, package: Path) -> dict:
        rng = random.Random(seed)
        land = IslandMap.island_mask(rng)
        grass = [[land[y][x] and IslandMap.neighbors(land, x, y) == 8 for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        plateau = IslandMap.plateau_mask(grass, rng)
        cliff = [[y > 0 and plateau[y - 1][x] and not plateau[y][x] for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        walkable = [[land[y][x] and not plateau[y][x] and not cliff[y][x] for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]

        center = (IslandMap.WIDTH // 2, IslandMap.HEIGHT // 2)
        while not all(IslandMap.filled(walkable, center[0] + dx, center[1] + dy) and grass[center[1] + dy][center[0] + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1)):
            center = (center[0] - 1, center[1] + 1)

        # Enemies wade ashore at walkable coast cells spread evenly around the island.
        coast = [(x, y) for y in range(IslandMap.HEIGHT) for x in range(IslandMap.WIDTH) if walkable[y][x] and not grass[y][x]]
        spawns = [min(coast, key=lambda cell: IslandMap.bearing_gap(center, cell, step / 12 * math.tau)) for step in range(12)]

        # Worn paths lead from a clearing around the fire to three of the beaches.
        path = [[False] * IslandMap.WIDTH for _ in range(IslandMap.HEIGHT)]
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                path[y][x] = grass[y][x] and walkable[y][x] and math.hypot(x - center[0], y - center[1]) <= 1.6
        grassy = [[walkable[y][x] and grass[y][x] for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        meadow = [(x, y) for y in range(IslandMap.HEIGHT) for x in range(IslandMap.WIDTH) if grassy[y][x]]
        for spawn in (spawns[1], spawns[5], spawns[9]):
            inland = min(meadow, key=lambda cell: (cell[0] - spawn[0]) ** 2 + (cell[1] - spawn[1]) ** 2)
            for x, y in IslandMap.trail(grassy, center, inland, rng):
                path[y][x] = True

        firstgid = {"terrain.tsj": 1, "foam.tsj": 1 + IslandMap.TERRAIN_COLUMNS * IslandMap.TERRAIN_ROWS}
        firstgid["decorations.tsj"] = firstgid["foam.tsj"] + IslandMap.FOAM_FRAMES

        foam = [0] * (IslandMap.WIDTH * IslandMap.HEIGHT)
        for y in range(IslandMap.HEIGHT):
            for x in range(IslandMap.WIDTH):
                if land[y][x] and IslandMap.neighbors(land, x, y) < 8:
                    foam[y * IslandMap.WIDTH + x] = firstgid["foam.tsj"]

        objects = IslandMap.Objects()

        gameplay = [
            objects.new(name="campfire", type="campfire", x=(center[0] + 0.5) * IslandMap.TILE, y=(center[1] + 0.5) * IslandMap.TILE, point=True),
            objects.new(name="player_start", type="player_start", x=(center[0] + 0.5) * IslandMap.TILE, y=(center[1] + 2.5) * IslandMap.TILE, point=True),
        ]

        # Trees and sheep live in four regions around the fire, each the land bounds of one quarter of the island.
        for qx, qy in ((0, 0), (1, 0), (0, 1), (1, 1)):
            cells = [(x, y) for y in range(IslandMap.HEIGHT) for x in range(IslandMap.WIDTH) if walkable[y][x] and (x >= center[0]) == bool(qx) and (y >= center[1]) == bool(qy)]
            if cells:
                left = min(x for x, _ in cells) * IslandMap.TILE
                top = min(y for _, y in cells) * IslandMap.TILE
                right = (max(x for x, _ in cells) + 1) * IslandMap.TILE
                bottom = (max(y for _, y in cells) + 1) * IslandMap.TILE
                gameplay.append(objects.new(name=f"wilds_{qx}{qy}", type="wilds", x=left, y=top, width=right - left, height=bottom - top))
        for step, (x, y) in enumerate(spawns):
            gameplay.append(objects.new(name=f"spawn_{step}", type="enemy_spawn", x=(x + 0.5) * IslandMap.TILE, y=(y + 0.5) * IslandMap.TILE, point=True))

        frames, _ = IslandMap.atlas_frames(package, "props")
        clouds_frames, _ = IslandMap.atlas_frames(package, "clouds")
        decoration = functools.partial(IslandMap.decoration, objects, frames, clouds_frames, firstgid["decorations.tsj"])

        taken: set[tuple[int, int]] = set()
        decorations = []
        inland = ("bush", "bush_flowers", "boulder", "stones", "grass", "grass", "flowers", "flowers", "mushrooms")
        for _ in range(220):
            x, y = rng.randrange(IslandMap.WIDTH), rng.randrange(IslandMap.HEIGHT)
            if grassy[y][x] and not path[y][x] and (x, y) not in taken and math.hypot(x - center[0], y - center[1]) > 4:
                taken.add((x, y))
                decorations.append(decoration(rng.choice(inland), (x + rng.uniform(0.25, 0.75)) * IslandMap.TILE, (y + rng.uniform(0.6, 0.95)) * IslandMap.TILE))
        for _ in range(34):
            x, y = rng.choice(coast)
            if (x, y) not in taken:
                taken.add((x, y))
                decorations.append(decoration(rng.choice(("shell", "shell", "driftwood", "stones")), (x + rng.uniform(0.3, 0.7)) * IslandMap.TILE, (y + rng.uniform(0.55, 0.85)) * IslandMap.TILE))
        for _ in range(40):
            x, y = rng.randrange(IslandMap.WIDTH), rng.randrange(IslandMap.HEIGHT)
            near_land = any(IslandMap.filled(land, x + dx, y + dy) for dy in range(-3, 4) for dx in range(-3, 4))
            if not land[y][x] and IslandMap.neighbors(land, x, y) == 0 and near_land and (x, y) not in taken:
                taken.add((x, y))
                decorations.append(decoration("water_rock", (x + 0.5) * IslandMap.TILE, (y + 0.8) * IslandMap.TILE))
        clouds = [decoration(rng.choice(IslandMap.CLOUDS), rng.uniform(0, IslandMap.WIDTH * IslandMap.TILE), rng.uniform(300, IslandMap.HEIGHT * IslandMap.TILE)) for _ in range(7)]

        blocked = [[not walkable[y][x] for x in range(IslandMap.WIDTH)] for y in range(IslandMap.HEIGHT)]
        collision = [
            objects.new(type="collision", x=x * IslandMap.TILE, y=y * IslandMap.TILE, width=w * IslandMap.TILE, height=h * IslandMap.TILE) for x, y, w, h in IslandMap.merged_rectangles(blocked)
        ]

        terrain = firstgid["terrain.tsj"]
        # Corner layers sit half a tile right and down, and the cliff hangs one cell below the high ground it belongs to.
        corner = (IslandMap.TILE // 2, IslandMap.TILE // 2)
        water = {
            "id": 1,
            "name": "water",
            "type": "imagelayer",
            "x": 0,
            "y": 0,
            "opacity": 1,
            "visible": True,
            "image": f"{IslandMap.WORLD}/water.png",
            "imagewidth": 256,
            "imageheight": 256,
            "repeatx": True,
            "repeaty": True,
        }
        layers = [
            water,
            IslandMap.tile_layer(2, "foam", foam),
            IslandMap.tile_layer(3, "sand", IslandMap.corner_layer(land, "sand", terrain, above=grass), corner),
            IslandMap.tile_layer(4, "grass", IslandMap.corner_layer(grass, "grass", terrain, above=plateau), corner),
            IslandMap.tile_layer(5, "path", IslandMap.corner_layer(path, "path", terrain), corner),
            IslandMap.tile_layer(6, "shadow", IslandMap.shadow_layer(plateau, terrain), (corner[0] + 8, corner[1] + IslandMap.TILE + 16)),
            IslandMap.tile_layer(7, "cliffs", IslandMap.corner_layer(plateau, "rock", terrain, 1), (corner[0], corner[1] + IslandMap.TILE)),
            IslandMap.tile_layer(8, "plateau", IslandMap.corner_layer(plateau, "high", terrain), corner),
            IslandMap.object_layer(9, "decorations", decorations),
            IslandMap.object_layer(10, "gameplay", gameplay),
            IslandMap.object_layer(11, "collision", collision, **{"class": "collision", "visible": False}),
            IslandMap.object_layer(12, "clouds", clouds, opacity=0.45, parallaxx=1.25, parallaxy=1.25),
        ]
        return {
            "type": "map",
            "version": "1.10",
            "tiledversion": "1.12.2",
            "orientation": "orthogonal",
            "renderorder": "right-down",
            "width": IslandMap.WIDTH,
            "height": IslandMap.HEIGHT,
            "tilewidth": IslandMap.TILE,
            "tileheight": IslandMap.TILE,
            "infinite": False,
            "backgroundcolor": IslandMap.WATER_COLOR,
            "compressionlevel": -1,
            "nextlayerid": len(layers) + 1,
            "nextobjectid": objects.next_id,
            "properties": [{"name": "seed", "type": "int", "value": seed}],
            "tilesets": [{"firstgid": gid, "source": name} for name, gid in firstgid.items()],
            "layers": layers,
        }

    @staticmethod
    def main() -> None:
        parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
        parser.add_argument("--package", type=Path, default=Path(__file__).resolve().parents[1], help="The Haylen Island package folder, the sample that holds this tool by default.")
        parser.add_argument("--seed", type=int, default=20260927)
        args = parser.parse_args()

        world = args.package / "content" / "world"
        for name in ("terrain.png", "foam.png", "water.png", "props.json", "clouds.json"):
            if not (world / name).is_file():
                sys.exit(f'The tileset image or atlas "{world / name}" is missing.')
        maps = args.package / "content" / "maps"
        maps.mkdir(parents=True, exist_ok=True)
        for name, tileset in IslandMap.tilesets(args.package).items():
            (maps / name).write_text(json.dumps(tileset, indent=2) + "\n", encoding="utf-8")
        (maps / "island.tmj").write_text(json.dumps(IslandMap.build_map(args.seed, args.package), indent=2) + "\n", encoding="utf-8")
        print(f'Wrote the island map and its tilesets to "{maps}".')


if __name__ == "__main__":
    IslandMap.main()
