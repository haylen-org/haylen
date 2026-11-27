"""The maps of the Tiled tests that games read: objects and templates, properties, collision, spawning, y sorting, ray casts and the garden that the automapping rules finish."""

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


class MapsPlay:
    """Writes the maps of the Tiled tests that games read."""

    @staticmethod
    def objects(folder: Path) -> None:
        """A meadow with every object shape of Tiled marking places of it: a fenced plot, a pond, a log bridge, a spawn point, a flower bed, a trail and a label, with tile objects and the lamps and signs of the templates."""
        width, height = 28, 12
        # The places stand two columns in from the left, so the meadow runs on past them on both sides.
        shift = 64
        builder = (
            MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.PROPS_GID, Nature.PROPS).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS).tileset(Nature.SCENERY_GID, Nature.SCENERY)
        )
        ground = Ground(width, height, 91)
        ground.blob("water", 11.5, 3.2, 2.6, 1.8)
        ground.road("path", [(0, 8.5), (10, 8), (16, 9.5), (28, 9)], 0.8)
        o = builder.object
        shapes = [
            o(name="plot", type="area", x=40 + shift, y=40, width=160, height=96, rotation=8),
            o(name="pond", type="area", x=232 + shift, y=40, width=148, height=112, ellipse=True),
            o(name="bridge", type="area", x=440 + shift, y=72, width=176, height=56, capsule=True),
            o(name="spawn", type="spawn", x=684 + shift, y=96, point=True),
            o(name="flower bed", type="area", x=72 + shift, y=200, polygon=[{"x": 0, "y": 0}, {"x": 104, "y": -28}, {"x": 136, "y": 40}, {"x": 64, "y": 92}, {"x": -16, "y": 64}], rotation=-6),
            o(name="trail", type="path", x=248 + shift, y=216, polyline=[{"x": 0, "y": 0}, {"x": 56, "y": 48}, {"x": 128, "y": 8}, {"x": 200, "y": 56}]),
            o(
                name="label",
                type="label",
                x=504 + shift,
                y=168,
                width=200,
                height=64,
                text={"text": "Text objects wrap and align", "wrap": True, "halign": "center", "valign": "center", "pixelsize": 20, "color": "#ff1e1b33", "bold": True},
            ),
        ]
        props = Props(builder)
        props.at("chest", 5.2 * 32, 11.4 * 32, "chest", type="chest")
        props.at("tree", 8.2 * 32, 11.6 * 32, "tree", type="tree")
        props.at("crate", 10.6 * 32, 11.4 * 32, "big crate", type="crate", scale=1.3, rotation=8)
        props.at("log", 18.6 * 32, 3.95 * 32, "log", type="log")
        templates = [
            {"id": builder.next_object, "template": "../templates/lamp.tj", "x": 352 + shift, "y": 376},
            {"id": builder.next_object + 1, "template": "../templates/lamp.tj", "x": 432 + shift, "y": 376, "properties": [TiledJson.prop("lit", "bool", False)]},
            {"id": builder.next_object + 2, "template": "../templates/sign.tj", "x": 560 + shift, "y": 376},
            {"id": builder.next_object + 3, "template": "../templates/sign.tj", "x": 664 + shift, "y": 376, "name": "exit sign", "properties": [TiledJson.prop("text", "string", "Exit this way")]},
        ]
        builder.next_object += len(templates)
        # The grass under the text object keeps its flowers away, so the text reads on plain grass.
        rng = random.Random(92)
        builder.add(
            builder.tiles("ground", functools.partial(MapsPlay.objects_grass, ground, rng)),
            ground.layer(builder, "path", "path"),
            ground.layer(builder, "water", "water"),
            builder.objects("shapes", shapes),
            builder.objects("props", props.objects),
            builder.objects("templates", templates),
        )
        builder.save(folder / "objects.tmj")

    @staticmethod
    def properties(folder: Path) -> None:
        """A clearing whose map, layers, objects and tiles hold custom properties of every type: a treasure, its guard and a haunted corner of the woods."""
        width, height = 24, 12
        builder = (
            MapBuilder(width, height, **{"class": "level"})
            .tileset(1, Nature.TERRAIN)
            .tileset(Nature.PROPS_GID, Nature.PROPS)
            .tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS)
            .tileset(Nature.SCENERY_GID, Nature.SCENERY)
        )
        ground = Ground(width, height, 95)
        ground.blob("water", 18.5, 4.5, 3.2, 2.4)
        treasure = builder.object(
            name="Treasure",
            type="chest",
            gid=Nature.gid(Tilesets.CHEST),
            x=448,
            y=304,
            width=48,
            height=48,
            properties=[
                TiledJson.prop("reward", "class", {"gold": 250, "item": "lantern", "rarity": {"tier": 2, "glow": "#ffffd54f"}}, "Reward"),
                TiledJson.prop("locked", "bool", True),
            ],
        )
        guard = builder.object(
            name="Guard",
            type="npc",
            x=352,
            y=320,
            point=True,
            properties=[
                TiledJson.prop("watches", "object", treasure["id"]),
                TiledJson.prop("mood", "string", "sleepy", "Mood"),
                TiledJson.prop("route", "list", [TiledJson.item("int", 3), TiledJson.item("int", 7), TiledJson.item("int", 12)]),
            ],
        )
        zone = builder.object(
            name="Haunted zone",
            type="zone",
            x=48,
            y=48,
            width=224,
            height=160,
            properties=[
                TiledJson.prop("fog", "color", "#a0a070e0"),
                TiledJson.prop("difficulty", "int", 2, "Difficulty"),
            ],
        )
        builder.document["properties"] = [
            TiledJson.prop("title", "string", "Every property type"),
            TiledJson.prop("level", "int", 3),
            TiledJson.prop("gravity", "float", 9.81),
            TiledJson.prop("night", "bool", False),
            TiledJson.prop("tint", "color", "#ff4fc3f7"),
            TiledJson.prop("tileset art", "file", "../tiles/terrain.png"),
            TiledJson.prop("boss", "object", guard["id"]),
            TiledJson.prop("stats", "class", {"health": 100, "speed": 2.5, "banner": "#ffe57373", "spawn": {"x": 64, "y": 96}}, "Stats"),
            TiledJson.prop(
                "loot",
                "list",
                [
                    TiledJson.item("string", "sword"),
                    TiledJson.item("int", 3),
                    TiledJson.item("float", 0.5),
                    TiledJson.item("bool", True),
                    TiledJson.item("color", "#ffba68c8"),
                    TiledJson.item("list", [TiledJson.item("string", "nested"), TiledJson.item("int", 2)]),
                ],
            ),
            TiledJson.prop("weather", "string", "rain", "Weather"),
        ]
        rng = random.Random(96)
        trees = Props(builder)
        for cell in ((1, 4), (3, 7), (6, 6), (7, 4), (2, 10), (6, 10), (22, 10), (12, 4)):
            trees.on(rng.choice(("pine", "pine", "tree")), cell, rng, scale=0.9)
        for cell in ((4, 4), (8, 8), (17, 9)):
            trees.on(rng.choice(("mushrooms", "stump", "bush")), cell, rng)
        meadow = ground.meadow(builder, 97, properties=[TiledJson.prop("season", "string", "autumn"), TiledJson.prop("walkable", "bool", True)])
        builder.add(
            meadow,
            ground.layer(builder, "water", "water"),
            builder.objects("woods", trees.objects),
            builder.objects("things", [treasure, guard, zone], properties=[TiledJson.prop("owner", "string", "the test project")]),
        )
        builder.save(folder / "properties.tmj")

    @staticmethod
    def collision(folder: Path) -> None:
        """A walled yard whose walls, rocks, bushes and fences collide through the shapes of their tiles, with a pond and a lava pit as sensors and a log, a rock pile and a rope as collision objects."""
        width, height = 24, 13
        builder = MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS).tileset(Nature.SCENERY_GID, Nature.SCENERY)
        ground = Ground(width, height, 98)
        ground.blob("water", 18, 9.5, 3.2, 2.2)
        ground.blob("lava", 7.6, 10.4, 1.8, 1.3)
        o = builder.object
        shapes = [
            o(
                name="rock pile",
                type="collision",
                x=404,
                y=352,
                polygon=[{"x": 0, "y": 0}, {"x": 4, "y": -34}, {"x": 26, "y": -66}, {"x": 54, "y": -78}, {"x": 76, "y": -62}, {"x": 84, "y": -22}, {"x": 72, "y": 0}],
            ),
            o(name="pond", type="collision", x=478, y=238, width=196, height=132, ellipse=True, properties=[TiledJson.prop("sensor", "bool", True)]),
            o(name="rope", type="collision", x=416, y=64, polyline=[{"x": 0, "y": 0}, {"x": 56, "y": 24}, {"x": 120, "y": 10}, {"x": 176, "y": 34}]),
            o(name="log", type="collision", x=50, y=228, width=124, height=72, capsule=True),
            o(name="pit", type="collision", x=184, y=292, width=120, height=86, ellipse=True, properties=[TiledJson.prop("sensor", "bool", True)]),
        ]
        # The flower patches keep to open grass, away from the shores of the pond and the pit.
        flowers = {cell for cell in ((7, 3), (10, 2), (22, 2), (15, 2)) if not ground.touches(*cell)}
        # The rock pile hugs the outline of the three rocks it stacks.
        art = Props(builder)
        for x, y in ((428, 352), (464, 336), (454, 312)):
            art.at("rock", x, y)
        art.at("log", 112, 304, scale=1.8)
        builder.add(
            ground.meadow(builder, 99),
            ground.layer(builder, "water", "water", properties=[TiledJson.prop("collision", "bool", False)]),
            ground.layer(builder, "lava", "lava", properties=[TiledJson.prop("collision", "bool", False)]),
            builder.tiles("walls", functools.partial(MapsPlay.collision_walls, width, height)),
            builder.tiles("decor", functools.partial(MapsPlay.collision_decor, flowers), properties=[TiledJson.prop("collision", "bool", False)]),
            builder.tiles("fences", MapsPlay.collision_fences, properties=[TiledJson.prop("category", "int", 2)]),
            builder.objects("art", art.objects),
            builder.objects("shapes", shapes, **{"class": "collision"}),
        )
        builder.save(folder / "collision.tmj")

    @staticmethod
    def spawning(folder: Path) -> None:
        """A meadow in a group that moves its objects, whose hidden layer of objects becomes coins, slimes, chests, a sign and the start of the player through factories by class."""
        width, height = 22, 11
        builder = (
            MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.PROPS_GID, Nature.PROPS).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS).tileset(Nature.SCENERY_GID, Nature.SCENERY)
        )
        ground = Ground(width, height, 100)
        ground.road("path", [(0, 5.5), (7, 5), (14, 6), (22, 5.5)], 0.8)
        rng = random.Random(97)
        o = builder.object
        entities = [o(name="start", type="player_start", x=56, y=150, point=True)]
        # The entities keep to cells of their own, clear of the trees, bushes and chests around them.
        coins = [(9, 2), (11, 3), (13, 2), (16, 3), (15, 8), (17, 8), (11, 8), (18, 2), (6, 9)]
        for index, (column, row) in enumerate(coins):
            entities.append(
                o(
                    name=f"coin {index + 1}",
                    type="coin",
                    gid=Nature.gid(Tilesets.COIN),
                    x=column * 32,
                    y=row * 32 + 28,
                    width=40,
                    height=40,
                    properties=[TiledJson.prop("value", "int", rng.choice([5, 10, 25]))],
                )
            )
        for index, (column, row) in enumerate(((7, 7), (12, 4), (15, 6), (4, 9))):
            entities.append(o(name=f"slime {index + 1}", type="slime", gid=Nature.gid(Tilesets.SLIME), x=column * 32, y=row * 32 + 28, width=48, height=48))
        for index, (loot, column) in enumerate((("A key", 2), ("A map", 9), ("Gold", 18))):
            entities.append(
                o(name=f"chest {index + 1}", type="chest", gid=Nature.gid(Tilesets.CHEST), x=column * 32, y=10 * 32 - 2, width=48, height=48, properties=[TiledJson.prop("loot", "string", loot)])
            )
        entities.append(
            o(name="welcome", type="sign", gid=Nature.gid(Tilesets.SIGN), x=4 * 32, y=5 * 32 - 2, width=48, height=48, properties=[TiledJson.prop("text", "string", "Welcome to the meadow")])
        )
        entities.append(o(name="note", type="marker", x=600, y=60, point=True))
        zone = builder.group("zone", [builder.objects("entities", entities, visible=False)], offsetx=24, offsety=8)
        props = Props(builder)
        for cell in ((0, 3), (20, 3), (20, 9), (13, 10)):
            props.on(rng.choice(("tree", "pine")), cell, rng, scale=0.85)
        for cell in ((3, 7), (14, 3), (19, 6)):
            props.on(rng.choice(("bush", "blossoms", "rock")), cell, rng)
        builder.add(ground.meadow(builder, 98), ground.layer(builder, "path", "path"), builder.objects("props", props.objects), zone)
        builder.save(folder / "spawning.tmj")

    @staticmethod
    def ysort(folder: Path) -> None:
        """A village green crossed by two roads, with woods, lamps and fences to walk behind and in front of."""
        width, height = 36, 22
        builder = MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.PROPS_GID, Nature.PROPS).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS)
        rng = random.Random(99)
        trees = []
        # A tree stands just above where the hero starts, so the hero starts half behind it.
        trees.append(builder.object(name="tree", type="tree", gid=Nature.PROPS_GID + Tilesets.TREE, x=18 * 32 + 26, y=11 * 32 - 2, width=48, height=96))
        for _ in range(46):
            column, row = rng.randrange(1, 35), rng.randrange(2, 22)
            if row in (9, 10, 11, 12, 13) or column in (16, 17, 18, 19):
                continue
            kind = rng.choice([Tilesets.TREE, Tilesets.TREE, Tilesets.PINE, Tilesets.LAMP])
            size = (32, 64) if kind == Tilesets.LAMP else (48, 96)
            trees.append(
                builder.object(
                    name="tree" if kind != Tilesets.LAMP else "lamp", type="tree", gid=Nature.PROPS_GID + kind, x=column * 32 + rng.randrange(-8, 8), y=row * 32, width=size[0], height=size[1]
                )
            )
        builder.add(
            builder.tiles("ground", functools.partial(MapsPlay.ysort_ground, rng)),
            builder.tiles("paths", MapsPlay.ysort_paths),
            builder.tiles("fences", MapsPlay.ysort_fences),
            builder.objects("props", trees),
        )
        builder.save(folder / "ysort.tmj")

    @staticmethod
    def raycasts(folder: Path) -> None:
        """A walled garden whose wall cells, crates, fence and pond stop rays through the walls layer, and whose stone pillar, pine, rope, log and crate stop rays as objects."""
        width, height = 24, 12
        builder = (
            MapBuilder(width, height).tileset(1, Nature.TERRAIN).tileset(Nature.PROPS_GID, Nature.PROPS).tileset(Nature.TRANSITIONS_GID, Nature.TRANSITIONS).tileset(Nature.SCENERY_GID, Nature.SCENERY)
        )
        ground = Ground(width, height, 101)
        ground.blob("water", 8, 3.6, 2.6, 1.8)
        o = builder.object
        obstacles = [
            o(name="pillar", type="stone", gid=Nature.SCENERY_GID + Tilesets.SHRINE, x=556, y=328, width=72, height=90),
            o(name="pine", type="wood", gid=Nature.PROPS_GID + Tilesets.PINE, x=404, y=344, width=56, height=112),
            o(name="rope", type="rope", x=72, y=328, polyline=[{"x": 0, "y": 0}, {"x": 72, "y": 28}, {"x": 144, "y": 0}]),
            o(name="log", type="wood", gid=Nature.SCENERY_GID + Tilesets.LOG, x=224, y=232, width=96, height=62),
            o(name="crate", type="crate", gid=Nature.gid(Tilesets.CRATE), x=640, y=168, width=40, height=40),
        ]
        builder.add(ground.meadow(builder, 102), builder.tiles("walls", functools.partial(MapsPlay.raycasts_walls, width, height, ground)), builder.objects("obstacles", obstacles))
        builder.save(folder / "raycasts.tmj")

    @staticmethod
    def garden(folder: Path) -> None:
        """The garden that the automapping test finishes: ponds, sand and a winding path painted with plain tiles only, and the rule map that turns them into the corner sets of the transitions and scatters bushes, rocks, flowers and slimes."""
        width, height = 26, 13
        builder = MapBuilder(width, height).tileset(1, Nature.TERRAIN)
        plain = Ground(width, height, 103)
        plain.blob("water", 6, 4, 3.4, 2.4).blob("water", 19, 8.5, 4.2, 2.8).blob("water", 21.5, 2.5, 2.2, 1.6)
        # The path is wide enough that its diagonal stretch stays one piece, and it ends inside the garden, where its corner tiles round it off, since the corner rules cannot reach past the last column.
        plain.road("path", [(0, 9.5), (6, 9), (11, 6.5), (15, 5), (20.5, 4.8)], 0.8)

        # The layers that the rules write into wait empty under the actors, so the shores, the path and the decoration draw under the slimes.
        builder.add(
            builder.tiles("ground", functools.partial(MapsPlay.garden_cell, plain)),
            builder.tiles("water", MapsPlay.empty),
            builder.tiles("path", MapsPlay.empty),
            builder.tiles("decor", MapsPlay.empty),
            builder.objects("actors", []),
        )
        builder.save(folder / "maps" / "garden.tmj")
        MapsPlay.rules(folder / "rules" / "garden.tmj")

    @staticmethod
    def rules(path: Path) -> None:
        """The rule map of the garden. Each corner set has a rule for every mask of corners, whose input is the plain tile on the four cells of the corners that hold it and any other tile on the rest, and whose output is the tile of that mask on the cell of the top-left corner, so the shapes of the plain tiles become the corners of the transitions half a cell away. The plain tiles under them become grass, and open grass gets a bush, a rock or flowers now and then, and the path a slime."""
        sets = [("water", Nature.gid(Tilesets.WATER), Transitions.WATER), ("path", Nature.gid(Tilesets.DIRT), Transitions.PATH)]
        columns = 16
        rows_needed = len(sets) * 2 + 2
        width, height = columns * 3, rows_needed * 3
        builder = MapBuilder(width, height).tileset(1, "../tilesets/terrain.tsj").tileset(Nature.TRANSITIONS_GID, "../tilesets/transitions.tsj")
        inputs: dict[str, dict[tuple[int, int], int]] = {}
        inputnots: dict[str, dict[tuple[int, int], int]] = {}
        outputs: dict[str, dict[tuple[int, int], int]] = {}

        # The corner rules, one row of fifteen for each set.
        for index, (name, tile, row) in enumerate(sets):
            for mask in range(1, 16):
                x, y = (mask - 1) * 3, index * 3
                for bit, (dx, dy) in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
                    (inputs if mask >> bit & 1 else inputnots).setdefault(name, {})[(x + dx, y + dy)] = tile
                outputs.setdefault(name, {})[(x, y)] = Nature.TRANSITIONS_GID + Transitions.tile_id(row, mask)

        # The plain water and path become grass under the transitions.
        base = len(sets) * 3
        for index, (_, tile, _) in enumerate(sets):
            inputs.setdefault("plain", {})[(index * 3, base)] = tile
            outputs.setdefault("ground", {})[(index * 3, base)] = Nature.gid(Tilesets.GRASS)

        # Open grass, three by three cells, gets a decoration in its middle now and then.
        decor_y = base + 3
        for dx in range(3):
            for dy in range(3):
                inputs.setdefault("open", {})[(dx, decor_y + dy)] = Nature.gid(Tilesets.GRASS)

        layers = []
        for name, _, _ in sets:
            layers.append(builder.tiles("input_ground", MapsPlay.grid(inputs[name])))
            layers.append(builder.tiles("inputnot_ground", MapsPlay.grid(inputnots[name])))
            layers.append(builder.tiles(f"output_{name}", MapsPlay.grid(outputs[name])))
        layers.append(builder.tiles("input_ground", MapsPlay.grid(inputs["plain"])))
        layers.append(builder.tiles("output_ground", MapsPlay.grid(outputs["ground"])))
        layers.append(builder.tiles("input_ground", MapsPlay.grid(inputs["open"])))
        middle = (1, decor_y + 1)
        for index, (decoration, chance) in enumerate(((Tilesets.BUSH, 1.0), (Tilesets.ROCK, 0.6), (Tilesets.FLOWERS, 1.4))):
            layer_name = f"output{index + 1}_decor" if decoration != Tilesets.FLOWERS else f"output{index + 1}_ground"
            layers.append(builder.tiles(layer_name, MapsPlay.grid({middle: Nature.gid(decoration)}), properties=[TiledJson.prop("Probability", "float", chance)]))
        path_cell = (6, decor_y + 1)
        layers.append(builder.tiles("input_ground", MapsPlay.grid({path_cell: Nature.gid(Tilesets.DIRT)})))
        # The slime stands on the middle of its cell, and its origin, at its bottom-left corner, lies in the cell to the left, which joins the rule.
        layers.append(builder.objects("output_actors", [builder.object(name="slime", gid=Nature.gid(Tilesets.SLIME), x=path_cell[0] * 32 - 8, y=path_cell[1] * 32 + 28, width=48, height=48)]))
        options = [
            builder.object(
                name="sparse decoration", x=0, y=decor_y * 32, width=96, height=96, properties=[TiledJson.prop("Probability", "float", 0.3), TiledJson.prop("NoOverlappingOutput", "bool", True)]
            ),
            builder.object(
                name="rare slimes",
                x=(path_cell[0] - 1) * 32,
                y=(path_cell[1] - 1) * 32,
                width=96,
                height=96,
                properties=[TiledJson.prop("Probability", "float", 0.05), TiledJson.prop("NoOverlappingOutput", "bool", True)],
            ),
        ]
        layers.append(builder.objects("rule_options", options))
        builder.add(*layers)
        builder.save(path)

    @staticmethod
    def objects_grass(ground: Ground, rng: random.Random, column: int, row: int) -> int:
        """The grass of the objects map, without flowers under the text object."""
        under_label = 17 <= column <= 24 and 5 <= row <= 7
        return Nature.gid(Tilesets.FLOWERS if not under_label and not ground.touches(column, row) and rng.random() < 0.12 else Tilesets.GRASS)

    @staticmethod
    def collision_walls(width: int, height: int, column: int, row: int) -> int:
        if column in (0, width - 1) or row in (0, height - 1):
            return Nature.gid(Tilesets.WALL)
        if row == 6 and 2 <= column <= 8:
            return Nature.gid(Tilesets.HALF_WALL)
        if column == 12 and 2 <= row <= 8:
            return Nature.gid(Tilesets.WALL)
        if (column, row) in {(4, 3), (9, 9), (20, 3), (16, 5)}:
            return Nature.gid(Tilesets.ROCK)
        if (column, row) in {(3, 2), (9, 3), (11, 10), (21, 6)}:
            return Nature.gid(Tilesets.BUSH)
        return 0

    @staticmethod
    def collision_decor(flowers: set[tuple[int, int]], column: int, row: int) -> int:
        return Nature.gid(Tilesets.FLOWERS) if (column, row) in flowers else 0

    @staticmethod
    def collision_fences(column: int, row: int) -> int:
        return Nature.gid(Tilesets.FENCE) if row == 4 and 14 <= column <= 20 else 0

    @staticmethod
    def ysort_worn(column: int, line: int) -> int:
        """The roads of the y sorting map cross on the corners of the cells from edge to edge, so the transitions wear their edges into the grass."""
        return int(line in (10, 11, 12) or column in (17, 18, 19))

    @staticmethod
    def ysort_ground(rng: random.Random, column: int, row: int) -> int:
        return Nature.gid(Tilesets.FLOWERS if rng.random() < 0.06 else Tilesets.GRASS)

    @staticmethod
    def ysort_fences(column: int, row: int) -> int:
        return Nature.gid(Tilesets.FENCE) if row in (4, 16) and 3 <= column <= 13 else 0

    @staticmethod
    def ysort_paths(column: int, line: int) -> int:
        return (
            0 if Transitions.corner(Transitions.PATH, MapsPlay.ysort_worn, column, line) is None else Nature.TRANSITIONS_GID + Transitions.corner(Transitions.PATH, MapsPlay.ysort_worn, column, line)
        )

    @staticmethod
    def raycasts_walls(width: int, height: int, ground: Ground, column: int, row: int) -> int:
        if column in (0, width - 1) or row in (0, height - 1):
            return Nature.gid(Tilesets.WALL)
        water = ground.cells("water")(column, row)
        if water:
            return water
        if column == 15 and 2 <= row <= 6:
            return Nature.gid(Tilesets.WALL)
        if row == 8 and 3 <= column <= 10:
            return Nature.gid(Tilesets.FENCE)
        if (column, row) in {(19, 8), (20, 8), (19, 9), (4, 2), (20, 2)}:
            return Nature.gid(Tilesets.CRATE)
        return 0

    @staticmethod
    def garden_cell(plain: Ground, column: int, row: int) -> int:
        if plain.holds("water", column, row):
            return Nature.gid(Tilesets.WATER)
        if plain.holds("path", column, row):
            return Nature.gid(Tilesets.DIRT)
        return Nature.gid(Tilesets.GRASS)

    @staticmethod
    def empty(column: int, row: int) -> int:
        """An empty cell, of the layers that the rules write into."""
        return 0

    @staticmethod
    def grid(cells: dict[tuple[int, int], int]) -> Callable[[int, int], int]:
        """The cells of a layer of the rule map, 0 where the layer holds none."""
        return functools.partial(MapsPlay.grid_cell, cells)

    @staticmethod
    def grid_cell(cells: dict[tuple[int, int], int], column: int, line: int) -> int:
        return cells.get((column, line), 0)
