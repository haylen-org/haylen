"""The maps of the Tiled tests that show how maps look: every orientation, an infinite map, tile animations, image layers, groups and a world."""

import functools
import random
from collections.abc import Callable
from pathlib import Path

from ground import Ground
from map_builder import MapBuilder
from nature import Nature
from props import Props
from tiled_json import TiledJson
from tilesets import Tilesets
from transitions import Transitions
from value_noise import ValueNoise


class MapsViews:
    """Writes the maps of the Tiled tests that show how maps look."""

    @staticmethod
    def landscape(builder: MapBuilder, ground: Ground, seed: int, trees: int, bushes: int, extras: tuple[str, ...] = ()) -> Props:
        """Trees, bushes, rocks and flowering bushes on the open cells of a map, with `extras` placed among them once each."""
        rng = random.Random(seed)
        props = Props(builder)
        # Trees stand four cells tall, so they keep off the top rows and the side columns, where they would leave the map, and the smaller props keep off the first row, which they would reach past.
        cells = [(column, row) for column, row in ground.open_cells() if 1 <= column <= ground.width - 2 and row >= 1]
        planted = Nature.scatter([(column, row) for column, row in cells if row >= 4], trees, 2.4, seed)
        for cell in planted:
            props.on(rng.choice(("tree", "tree", "pine")), cell, rng)
        small = Nature.scatter(cells, bushes + len(extras), 1.6, seed + 1, planted)
        # The extras stand taller than a cell, so they take cells from the third row on.
        tall = [cell for cell in small if cell[1] >= 2][: len(extras)]
        for kind, cell in zip(extras, tall, strict=False):
            props.on(kind, cell, rng)
        for cell in small:
            if cell not in tall:
                props.on(rng.choice(("bush", "bush", "rock", "blossoms", "mushrooms")), cell, rng)
        return props

    @staticmethod
    def orthogonal(folder: Path) -> None:
        """A meadow with a lake, a road that winds around it and woods, with a lamp, a sign post and a well by the road."""
        width, height = 29, 12
        builder = (
            MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.PROPS_GID, Nature.PROPS).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS).tileset(Nature.SCENERY_GID, Nature.SCENERY)
        )
        ground = Ground(width, height, 11)
        ground.blob("water", 22.5, 7.5, 5.2, 3.4).blob("water", 26.5, 3.5, 2.5, 2.2)
        ground.road("path", [(0, 4.5), (9, 4), (14, 6.5), (16.5, 10), (16, 12.5)], 0.9)
        rng = random.Random(12)
        props = MapsViews.landscape(builder, ground, 13, 10, 14, ("well", "campfire", "stump"))
        props.at("lamp", 10.4 * 32, 3.2 * 32)
        props.at("signpost", 14.3 * 32, 9.2 * 32)
        for x in (1.2, 4.1):
            props.on("reeds", (int(22 + x), 4), rng)
        builder.add(ground.meadow(builder, 12), ground.layer(builder, "path", "path"), ground.layer(builder, "water", "water"), builder.objects("props", props.objects))
        builder.save(folder / "orthogonal.tmj")

    @staticmethod
    def diamond_map(folder: Path, name: str, width: int, height: int, **extra) -> None:
        builder = MapBuilder(width, height, 64, 32, **extra).tileset(1, "../tilesets/diamonds.tsj")
        heights = ValueNoise(width, height, 5, 21)
        builder.add(builder.tiles("ground", functools.partial(MapsViews.diamond_cell, heights)))
        builder.save(folder / f"{name}.tmj")

    @staticmethod
    def hexagonal(folder: Path) -> None:
        builder = MapBuilder(16, 12, 56, 64, "hexagonal", hexsidelength=32, staggeraxis="y", staggerindex="odd").tileset(1, "../tilesets/hexagons.tsj")
        heights = ValueNoise(16, 12, 4, 31)
        builder.add(builder.tiles("ground", functools.partial(MapsViews.hexagonal_cell, heights)))
        builder.save(folder / "hexagonal.tmj")

    @staticmethod
    def oblique(folder: Path) -> None:
        """A meadow leaning by its skew, with a pond and a road whose corner sets lean with it."""
        width, height = 24, 12
        builder = MapBuilder(width, height, orientation="oblique", skewx=16, skewy=0).tileset(1, Nature.TERRAIN).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS)
        ground = Ground(width, height, 41)
        ground.blob("water", 16, 6, 4.5, 3.2)
        ground.road("path", [(0, 3), (8, 4), (10, 12)], 0.9)
        rng = random.Random(42)
        builder.add(
            ground.meadow(builder, 41), ground.layer(builder, "path", "path"), ground.layer(builder, "water", "water"), builder.tiles("decor", functools.partial(MapsViews.oblique_decor, ground, rng))
        )
        builder.save(folder / "oblique.tmj")

    @staticmethod
    def infinite(folder: Path) -> None:
        """Chunks of an endless coast, some at negative cells, with lakes, beaches and a road that cross the edges of the chunks."""
        builder = MapBuilder(48, 32, infinite=True).tileset(1, Nature.TERRAIN).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS)
        chunks = [(-32, -16), (-16, -16), (0, -16), (-16, 0), (0, 0), (16, 0), (0, 16), (16, 16), (32, 16)]
        offset = 32
        ground = Ground(96, 64, 51)
        # Two scales of noise give the lakes rounded, uneven shores instead of the straight runs of one coarse lattice.
        coarse, fine = ValueNoise(97, 65, 9, 52), ValueNoise(97, 65, 4, 54)
        ground.paint("water", functools.partial(MapsViews.coast_below, coarse, fine, 0.36))
        ground.paint("sand", functools.partial(MapsViews.coast_below, coarse, fine, 0.41))
        ground.road("path", [(4, 30), (30, 26), (52, 38), (80, 34), (95, 46)], 0.9)
        # The road ends where the beach begins, so its own corner tiles round it off at the sand.
        ground.corners["path"] -= ground.corners["sand"]
        rng = random.Random(53)
        # The chunks reach negative cells, which the ground holds from 0.
        builder.add(
            builder.chunked("ground", chunks, 16, MapsViews.shifted(functools.partial(MapsViews.infinite_grass, ground, rng), offset)),
            builder.chunked("sand", chunks, 16, MapsViews.shifted(ground.cells("sand"), offset)),
            builder.chunked("path", chunks, 16, MapsViews.shifted(ground.cells("path"), offset)),
            builder.chunked("water", chunks, 16, MapsViews.shifted(ground.cells("water"), offset)),
            builder.chunked("decor", chunks, 16, MapsViews.shifted(functools.partial(MapsViews.infinite_decor, ground, rng), offset)),
        )
        builder.save(folder / "infinite.tmj")

    @staticmethod
    def animations(folder: Path) -> None:
        """A courtyard under a castle wall with torches, a pond and a lava pit whose tiles play their frames, and coins and slimes that are animated tile objects."""
        width, height = 26, 11
        builder = MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS).tileset(Nature.SCENERY_GID, Nature.SCENERY)
        ground = Ground(width, height, 61)
        ground.blob("water", 6.5, 7.6, 3.8, 2.3)
        ground.blob("lava", 19.5, 7.8, 3.4, 2.2)
        # The dirt under the wall ends in a ragged edge on the grass.
        ground.paint("path", functools.partial(MapsViews.ragged_dirt, ground))
        # The full cells of the pit mix the frames of the lava, so the pit never shows one tile repeated in a grid.
        lava = ground.cells("lava")
        full = Nature.TRANSITIONS_GID + Transitions.tile_id(Transitions.LAVA, 15)

        props = Props(builder)
        for index in range(8):
            coin = props.at("coin", (5.2 + index * 2.2) * 32, (5.1 - 0.35 * (index % 2)) * 32, f"coin {index + 1}", type="coin")
            coin["gid"] = Nature.gid(Tilesets.COIN + index % 4)
        for index, (x, y) in enumerate(((12.2, 7.6), (13.8, 9.9), (12.0, 10.6))):
            props.at("slime", x * 32, y * 32, f"slime {index + 1}", type="slime")
        rng = random.Random(62)
        decor = Props(builder)
        for cell in ((1, 4), (24, 4)):
            decor.on("barrel", cell, rng)
        builder.add(
            ground.meadow(builder, 63),
            ground.layer(builder, "path", "path"),
            ground.layer(builder, "water", "water"),
            builder.tiles("lava", functools.partial(MapsViews.varied_lava, lava, full)),
            builder.tiles("walls", MapsViews.courtyard_wall),
            builder.objects("decor", decor.objects),
            builder.objects("animated", props.objects),
        )
        builder.save(folder / "animations.tmj")

    @staticmethod
    def parallax(folder: Path) -> None:
        # Parallax is measured from the middle of the map height, so layers that follow the camera line up with the map when the camera shows its middle. The grid is 64 units, so the bushes of the front layer draw large.
        builder = MapBuilder(40, 6, 64, 64, backgroundcolor="#ff8fd3f4", parallaxoriginx=0, parallaxoriginy=192).tileset(1, Nature.TERRAIN)
        rng = random.Random(61)

        # The ground is a strip seen from the side, whose grass covers the foot of the near hills, so the trees stand on it.
        builder.add(
            builder.image("sky", "../images/sky.png", 16, 384, repeatx=True, parallaxx=0, parallaxy=0),
            builder.image("clouds", "../../camera-2d/clouds.png", 1024, 322, repeatx=True, parallaxx=0.15, parallaxy=0.15, offsety=-20, opacity=0.9),
            builder.image("far hills", "../images/hills-far.png", 640, 200, repeatx=True, parallaxx=0.3, parallaxy=1, offsety=110, tintcolor="#ffb8c8dc"),
            builder.image("near hills", "../images/hills-near.png", 640, 160, repeatx=True, parallaxx=0.6, parallaxy=1, offsety=140),
            builder.image("ground", "../images/ground.png", 640, 112, repeatx=True, offsety=272),
            builder.tiles("front", functools.partial(MapsViews.front_bushes, rng), parallaxx=1.4, parallaxy=1, offsety=-64),
        )
        builder.save(folder / "parallax.tmj")

    @staticmethod
    def groups(folder: Path) -> None:
        """A village on an island that floats over the sea: the sea and its reefs far below in a group that lags behind the camera, the island, and a town group whose walls move and tint together, with an upstairs group of roofs that leads the camera as if nearer."""
        # With the parallax origin in the middle of the map, every group lines up when the camera centers the map and drifts as it moves away.
        width, height = 28, 15
        builder = (
            MapBuilder(width, height, parallaxoriginx=width * 16, parallaxoriginy=height * 16)
            .tileset(1, Nature.TERRAIN)
            .tileset(Nature.PROPS_GID, Nature.PROPS)
            .tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS)
            .tileset(Nature.SCENERY_GID, Nature.SCENERY)
            .tileset(Nature.ROOFS_GID, Nature.ROOFS)
        )
        island = Ground(width, height, 71)
        island.blob("sand", 14, 7.5, 13.6, 7.2, 0.3)
        island.blob("grass", 14, 7.5, 12.5, 6.3, 0.3)
        island.road("path", [(1.5, 7.6), (10, 7.4), (19, 7.6), (26.5, 7.3)], 0.7)
        houses = [(7, 3, 5, 4, Tilesets.CLAY), (16, 3, 6, 4, Tilesets.SLATE), (8, 8, 5, 4, Tilesets.THATCH), (17, 8, 5, 4, Tilesets.CLAY)]
        reef = random.Random(72)

        roofs = []
        for index, (x, y, w, h, roof) in enumerate(houses):
            roofs.append(builder.object(name=f"roof {index + 1}", type="roof", gid=Nature.ROOFS_GID + roof, x=x * 32 - 6, y=y * 32 - 10, width=w * 32 + 12, height=h * 32 + 6))
        rng = random.Random(73)
        props = Props(builder)
        for cell in ((4, 5), (24, 5), (13, 12), (4, 9), (24, 10), (13, 2)):
            props.on(rng.choice(("tree", "pine")), cell, rng, scale=0.9)
        props.on("well", (14, 6), rng, scale=0.8)
        props.on("blossoms", (14, 10), rng)
        props.on("barrel", (12, 6), rng)
        sea = builder.image("sea", "../images/sea.png", 128, 128, repeatx=True, repeaty=True)
        background = builder.group("background", [sea, builder.tiles("reefs", functools.partial(MapsViews.reefs, reef))], parallaxx=0.5, parallaxy=0.5, tintcolor="#ff9fb6d6")
        upstairs = builder.group("upstairs", [builder.objects("roofs", roofs)], offsety=-16, opacity=0.95, parallaxx=1.2, parallaxy=1.2)
        town = builder.group("town", [builder.tiles("walls", functools.partial(MapsViews.house_walls, houses)), upstairs], offsetx=0, offsety=0, tintcolor="#ffffe8c8")
        builder.add(background, island.layer(builder, "beach", "sand"), island.layer(builder, "ground", "grass"), island.layer(builder, "path", "path"), builder.objects("trees", props.objects), town)
        builder.save(folder / "groups.tmj")

    @staticmethod
    def world(folder: Path) -> None:
        """Five maps of 20 by 12 cells: a castle listed in the world file and four islands its pattern finds, whose beaches and seas meet at the edges of the maps."""
        castle = MapBuilder(20, 12, properties=[TiledJson.prop("title", "string", "Castle")]).tileset(1, "../" + Nature.TERRAIN)
        keep = {(column, row) for column in range(6, 14) for row in range(3, 9)}
        castle.add(castle.tiles("ground", MapsViews.castle_ground), castle.tiles("walls", functools.partial(MapsViews.castle_walls, keep)))
        castle.save(folder / "castle.tmj")
        for x in range(2):
            for y in range(2):
                index = x * 2 + y
                island = (
                    MapBuilder(20, 12, properties=[TiledJson.prop("title", "string", f"Island {x}, {y}")])
                    .tileset(1, "../" + Nature.TERRAIN)
                    .tileset(Nature.PROPS_GID, "../" + Nature.PROPS)
                    .tileset(Nature.TRANSITIONS_GID, "../" + Nature.TRANSITIONS)
                )
                center = (10 + (x - 0.5) * 1.5, 6 + (y - 0.5))
                ground = Ground(20, 12, 80 + index).blob("sand", center[0], center[1], 7.4, 4.4, 0.45).blob("grass", center[0], center[1], 5.4, 2.8, 0.45)
                ground.paint("water", functools.partial(MapsViews.off_sand, ground))
                ground.corners["grass"] &= ground.corners["sand"]
                rng = random.Random(110 + index)
                props = Props(island)
                meadow = [(c, r) for r in range(12) for c in range(20) if all(ground.holds("grass", c + dx, r + dy) for dx in (0, 1) for dy in (0, 1))]
                for cell in Nature.scatter(meadow, 4, 2.5, 120 + index):
                    props.on(rng.choice(("tree", "pine")), cell, rng, scale=0.8)
                island.add(
                    island.tiles("sand", MapsViews.sand),
                    ground.layer(island, "ground", "grass"),
                    ground.layer(island, "water", "water"),
                    island.objects("props", props.objects),
                )
                island.save(folder / f"island-{x}-{y}.tmj")
        TiledJson.save(
            {
                "type": "world",
                "maps": [{"fileName": "castle.tmj", "x": -640, "y": 0, "width": 640, "height": 384}],
                "patterns": [{"regexp": "island-(\\d+)-(\\d+)\\.tmj", "multiplierX": 640, "multiplierY": 384, "offsetX": 0, "offsetY": 0, "mapWidth": 640, "mapHeight": 384}],
                "onlyShowAdjacentMaps": False,
            },
            folder / "overworld.world",
        )

    @staticmethod
    def diamond_cell(heights: ValueNoise, column: int, row: int) -> int:
        value = heights.sample(column, row)
        if column == row or column == row + 1:
            return 4
        return 2 if value < 0.38 else (3 if value < 0.45 else 1)

    @staticmethod
    def hexagonal_cell(heights: ValueNoise, column: int, row: int) -> int:
        value = heights.sample(column, row)
        return 2 if value < 0.38 else (3 if value < 0.45 else (4 if value > 0.62 else 1))

    @staticmethod
    def oblique_decor(ground: Ground, rng: random.Random, column: int, row: int) -> int:
        return Nature.gid(rng.choice((Tilesets.BUSH, Tilesets.ROCK))) if not ground.touches(column, row) and rng.random() < 0.07 else 0

    @staticmethod
    def coast_below(coarse: ValueNoise, fine: ValueNoise, level: float, column: int, line: int) -> bool:
        """Tells whether the height of the coast of the infinite map, from its two scales of noise, lies below a level."""
        return coarse.sample(column, line) * 0.7 + fine.sample(column, line) * 0.3 < level

    @staticmethod
    def shifted(cell: Callable[[int, int], int], offset: int) -> Callable[[int, int], int]:
        """The cells of a layer moved by an offset, so chunks at negative cells read the ground from 0."""
        return functools.partial(MapsViews.shifted_cell, cell, offset)

    @staticmethod
    def shifted_cell(cell: Callable[[int, int], int], offset: int, column: int, row: int) -> int:
        return cell(column + offset, row + offset)

    @staticmethod
    def infinite_grass(ground: Ground, rng: random.Random, column: int, row: int) -> int:
        return Nature.gid(Tilesets.FLOWERS if not ground.touches(column, row) and rng.random() < 0.1 else Tilesets.GRASS)

    @staticmethod
    def infinite_decor(ground: Ground, rng: random.Random, column: int, row: int) -> int:
        return Nature.gid(rng.choice((Tilesets.BUSH, Tilesets.BUSH, Tilesets.ROCK))) if not ground.touches(column, row) and rng.random() < 0.06 else 0

    @staticmethod
    def ragged_dirt(ground: Ground, column: int, line: int) -> bool:
        """The dirt under the wall of the courtyard, which ends in a ragged edge on the grass."""
        return line <= 2 or (line == 3 and ground.wobble.sample(column + 1, line + 1) > 0.5)

    @staticmethod
    def courtyard_wall(column: int, row: int) -> int:
        """The wall of the courtyard, two cells tall, with its torches on the lower row."""
        if row == 0:
            return Nature.gid(Tilesets.WALL)
        if row == 1:
            return Nature.gid(Tilesets.TORCH if column % 5 == 2 else Tilesets.WALL)
        return 0

    @staticmethod
    def varied_lava(lava: Callable[[int, int], int], full: int, column: int, row: int) -> int:
        tile = lava(column, row)
        return Nature.TRANSITIONS_GID + Transitions.tile_id(Transitions.LAVA + (column * 3 + row * 5) % Transitions.FRAMES, 15) if tile == full else tile

    @staticmethod
    def front_bushes(rng: random.Random, column: int, row: int) -> int:
        """The bushes of the front layer of the parallax map, which pass nearer than the ground, so they stand on the grass at the bottom of the view."""
        return Nature.gid(Tilesets.BUSH) if row == 5 and rng.random() < 0.35 else 0

    @staticmethod
    def house_walls(houses: list[tuple[int, int, int, int, int]], column: int, row: int) -> int:
        for x, y, w, h, _ in houses:
            if x <= column < x + w and y <= row < y + h:
                return Nature.gid(Tilesets.WALL if row == y + h - 1 or column in (x, x + w - 1) or row == y else Tilesets.STONE)
        return 0

    @staticmethod
    def reefs(reef: random.Random, column: int, row: int) -> int:
        return Nature.gid(Tilesets.ROCK) if reef.random() < 0.05 else 0

    @staticmethod
    def castle_ground(column: int, row: int) -> int:
        return Nature.gid(Tilesets.STONE if 1 <= column <= 18 and 1 <= row <= 10 else Tilesets.GRASS)

    @staticmethod
    def castle_walls(keep: set[tuple[int, int]], column: int, row: int) -> int:
        if column in (0, 19) or row in (0, 11):
            return Nature.gid(Tilesets.TORCH if (column + row) % 6 == 3 and row in (0, 11) else Tilesets.WALL)
        if (column, row) in keep and (column in (6, 13) or row in (3, 8)) and not (row == 8 and column in (9, 10)):
            return Nature.gid(Tilesets.WALL)
        return 0

    @staticmethod
    def off_sand(ground: Ground, column: int, line: int) -> bool:
        return not ground.holds("sand", column, line)

    @staticmethod
    def sand(column: int, row: int) -> int:
        return Nature.gid(Tilesets.SAND)
