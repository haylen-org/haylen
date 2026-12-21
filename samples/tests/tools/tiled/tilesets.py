"""The tilesets and object templates of the Tiled tests, with tile classes, properties, animations and collision shapes."""

import struct
from pathlib import Path
from typing import ClassVar

from tiled_json import TiledJson


class Tilesets:
    """The tilesets and object templates of the Tiled tests and the local ids of their tiles."""

    TILESETS = Path(__file__).resolve().parents[2] / "content" / "tiled" / "tilesets"

    # Local tile ids of the terrain tileset, in the order of the tiles of `tiles/terrain.png`.
    GRASS, FLOWERS, DIRT, SAND, STONE, WALL, HALF_WALL, FENCE = range(8)
    WATER, LAVA = 8, 12
    TORCH, BUSH, ROCK, CRATE, CHEST, SPIKES, FLAG = 16, 18, 19, 20, 21, 22, 23
    COIN, SLIME, SIGN, KEY = 24, 28, 30, 31

    # Local tile ids of the props tileset.
    TREE, PINE, LAMP = 0, 1, 2

    # The tiles are painted at four times the size of the grid of the maps, which they fill because the tilesets draw them at the size of the grid. Each tile sits in a gutter of 16 copies of its edge pixels, and every tile with its gutter starts on a multiple of 32 pixels, so neither the linear filter nor the mip levels of a map drawn down to a thirty-second of its size read a neighbour.
    SCALE = 4
    MARGIN, SPACING = 16, 32
    GRID: ClassVar[dict[str, int | str]] = {"margin": MARGIN, "spacing": SPACING, "tilerendersize": "grid"}
    FULL: ClassVar[dict[str, int]] = {"width": 32, "height": 32}

    # The props of the island of the Camera tests, as their areas of `content/camera-2d/props.png` in the order of the tiles of the scenery tileset.
    SCENERY_IMAGE = "../../camera-2d/props.png"
    SCENERY = (
        ("shrine", (6, 6, 233, 292)),
        ("cottage", (251, 6, 280, 279)),
        ("well", (543, 6, 216, 272)),
        ("signpost", (771, 6, 205, 256)),
        ("stump", (6, 310, 313, 224)),
        ("log", (331, 310, 320, 208)),
        ("mushrooms", (663, 310, 252, 218)),
        ("flowers", (6, 546, 267, 246)),
        ("reeds", (285, 546, 226, 257)),
        ("lilies", (523, 546, 274, 167)),
        ("barrel", (809, 546, 182, 225)),
        ("campfire", (6, 815, 233, 231)),
    )
    SHRINE, COTTAGE, WELL, SIGNPOST, STUMP, LOG, MUSHROOMS, BLOSSOMS, REEDS, LILIES, BARREL, CAMPFIRE = range(12)

    # The roofs of the group layers test seen from straight above, as their areas of `tiles/roofs.png`, which `pack-roofs.py` packs.
    ROOFS_IMAGE = "../tiles/roofs.png"
    ROOFS = (
        ("clay", (6, 6, 238, 183)),
        ("slate", (256, 6, 234, 183)),
        ("thatch", (502, 6, 243, 184)),
    )
    CLAY, SLATE, THATCH = range(3)

    @staticmethod
    def atlas_size(columns: int, rows: int, tile_width: int, tile_height: int) -> tuple[int, int]:
        return 2 * Tilesets.MARGIN + columns * tile_width + (columns - 1) * Tilesets.SPACING, 2 * Tilesets.MARGIN + rows * tile_height + (rows - 1) * Tilesets.SPACING

    @staticmethod
    def shape(**fields) -> dict:
        """A collision shape given in the pixels of the grid, scaled to the pixels of the painted tile."""
        scaled = {key: value * Tilesets.SCALE if key in ("x", "y", "width", "height") else value for key, value in fields.items()}
        if "polygon" in fields:
            scaled["polygon"] = [{"x": point["x"] * Tilesets.SCALE, "y": point["y"] * Tilesets.SCALE} for point in fields["polygon"]]
        return TiledJson.collision(scaled)

    @staticmethod
    def terrain() -> dict:
        tiles = [
            {"id": Tilesets.FLOWERS, "probability": 0.3},
            {"id": Tilesets.WALL, "type": "wall", "properties": [TiledJson.prop("solid", "bool", True)], "objectgroup": Tilesets.shape(**Tilesets.FULL)},
            {"id": Tilesets.HALF_WALL, "type": "wall", "objectgroup": Tilesets.shape(y=16, width=32, height=16)},
            {"id": Tilesets.FENCE, "type": "fence", "objectgroup": Tilesets.shape(y=9, width=32, height=14)},
            {
                "id": Tilesets.WATER,
                "type": "water",
                "animation": TiledJson.animation(Tilesets.WATER, 4, 180),
                "properties": [TiledJson.prop("liquid", "bool", True), TiledJson.prop("depth", "float", 1.5)],
                "objectgroup": Tilesets.shape(**Tilesets.FULL, properties=[TiledJson.prop("sensor", "bool", True)]),
            },
            {
                "id": Tilesets.LAVA,
                "type": "lava",
                "animation": TiledJson.animation(Tilesets.LAVA, 4, 220),
                "properties": [TiledJson.prop("damage", "int", 5), TiledJson.prop("glow", "color", "#ffff7043")],
            },
            {"id": Tilesets.TORCH, "type": "wall", "animation": TiledJson.animation(Tilesets.TORCH, 2, 150), "objectgroup": Tilesets.shape(**Tilesets.FULL)},
            {"id": Tilesets.BUSH, "type": "bush", "objectgroup": Tilesets.shape(x=4, y=5, width=24, height=24, ellipse=True)},
            {
                "id": Tilesets.ROCK,
                "type": "rock",
                "objectgroup": Tilesets.shape(x=4, y=26, polygon=[{"x": 0, "y": 0}, {"x": 4, "y": -16}, {"x": 14, "y": -21}, {"x": 24, "y": -14}, {"x": 25, "y": 1}]),
            },
            {"id": Tilesets.CRATE, "type": "crate", "properties": [TiledJson.prop("breakable", "bool", True)], "objectgroup": Tilesets.shape(x=2, y=2, width=28, height=28)},
            {
                "id": Tilesets.CHEST,
                "type": "chest",
                "properties": [
                    TiledJson.prop(
                        "loot",
                        "list",
                        [TiledJson.item("string", "gold"), TiledJson.item("int", 25), TiledJson.item("list", [TiledJson.item("string", "potion"), TiledJson.item("color", "#ff66bb6a")])],
                    )
                ],
            },
            {"id": Tilesets.COIN, "type": "coin", "animation": TiledJson.animation(Tilesets.COIN, 4, 120), "properties": [TiledJson.prop("value", "int", 10)]},
            # The other frames of the coin spin from their own frame, so coins placed with them never turn in step.
            *(
                {
                    "id": Tilesets.COIN + start,
                    "type": "coin",
                    "animation": [{"duration": 120, "tileid": Tilesets.COIN + (start + frame) % 4} for frame in range(4)],
                    "properties": [TiledJson.prop("value", "int", 10)],
                }
                for start in range(1, 4)
            ),
            {"id": Tilesets.SLIME, "type": "slime", "animation": TiledJson.animation(Tilesets.SLIME, 2, 400), "properties": [TiledJson.prop("health", "int", 3)]},
        ]
        width, height = Tilesets.atlas_size(8, 4, 32 * Tilesets.SCALE, 32 * Tilesets.SCALE)
        return TiledJson.tileset(
            "terrain",
            "../tiles/terrain.png",
            width,
            height,
            32 * Tilesets.SCALE,
            32 * Tilesets.SCALE,
            tiles,
            **Tilesets.GRID,
            properties=[TiledJson.prop("style", "string", "painted in high definition")],
        )

    @staticmethod
    def props() -> dict:
        """Tall props that maps place as tile objects, which draw at the size of their objects."""
        tiles = [
            {"id": Tilesets.TREE, "type": "tree", "objectgroup": Tilesets.shape(x=11, y=50, width=10, height=12)},
            {"id": Tilesets.PINE, "type": "tree", "objectgroup": Tilesets.shape(x=12, y=52, width=8, height=10)},
            {
                "id": Tilesets.LAMP,
                "type": "lamp",
                "properties": [TiledJson.prop("light", "color", "#fffff59d"), TiledJson.prop("radius", "float", 96)],
                "objectgroup": Tilesets.shape(x=13, y=56, width=6, height=6),
            },
        ]
        width, height = Tilesets.atlas_size(3, 1, 32 * Tilesets.SCALE, 64 * Tilesets.SCALE)
        return TiledJson.tileset(
            "props", "../tiles/props.png", width, height, 32 * Tilesets.SCALE, 64 * Tilesets.SCALE, tiles, margin=Tilesets.MARGIN, spacing=Tilesets.SPACING, objectalignment="bottom"
        )

    @staticmethod
    def image_size(image: str) -> tuple[int, int]:
        """The width and height of a PNG named relative to the tilesets folder, read from its header."""
        header = (Tilesets.TILESETS / image).read_bytes()[16:24]
        return struct.unpack(">II", header)

    @staticmethod
    def collection(name: str, image: str, areas: tuple, alignment: str) -> dict:
        """An image collection whose tiles are areas of one image, which maps place as tile objects of any size."""
        width, height = Tilesets.image_size(image)
        tiles = [
            {"id": index, "type": kind, "image": image, "imagewidth": width, "imageheight": height, "x": x, "y": y, "width": area_width, "height": area_height}
            for index, (kind, (x, y, area_width, area_height)) in enumerate(areas)
        ]
        return {
            "columns": 0,
            "grid": {"height": 1, "orientation": "orthogonal", "width": 1},
            "margin": 0,
            "name": name,
            "objectalignment": alignment,
            "spacing": 0,
            "tilecount": len(tiles),
            "tiledversion": TiledJson.TILED_VERSION,
            "tileheight": max(area[3] for _, area in areas),
            "tiles": tiles,
            "tilewidth": max(area[2] for _, area in areas),
            "type": "tileset",
            "version": TiledJson.FORMAT_VERSION,
        }

    @staticmethod
    def scenery() -> dict:
        """The painted props of the Camera tests, standing on the middle of their bottom edge."""
        return Tilesets.collection("scenery", Tilesets.SCENERY_IMAGE, Tilesets.SCENERY, "bottom")

    @staticmethod
    def roofs() -> dict:
        """The roofs of the town of the group layers test, placed by their top-left corner like the walls under them."""
        return Tilesets.collection("roofs", Tilesets.ROOFS_IMAGE, Tilesets.ROOFS, "topleft")

    @staticmethod
    def diamonds() -> dict:
        width, height = Tilesets.atlas_size(4, 1, 64 * Tilesets.SCALE, 32 * Tilesets.SCALE)
        return TiledJson.tileset("diamonds", "../tiles/diamonds.png", width, height, 64 * Tilesets.SCALE, 32 * Tilesets.SCALE, **Tilesets.GRID)

    @staticmethod
    def hexagons() -> dict:
        width, height = Tilesets.atlas_size(4, 1, 56 * Tilesets.SCALE, 64 * Tilesets.SCALE)
        return TiledJson.tileset("hexagons", "../tiles/hexagons.png", width, height, 56 * Tilesets.SCALE, 64 * Tilesets.SCALE, **Tilesets.GRID)

    @staticmethod
    def lamp_template() -> dict:
        """A lamp post tile object with its light, which instances place and may override."""
        return {
            "type": "template",
            "tileset": {"firstgid": 1, "source": "../tilesets/props.tsj"},
            "object": {
                "gid": Tilesets.LAMP + 1,
                "width": 32,
                "height": 64,
                "name": "lamp",
                "type": "lamp",
                "rotation": 0,
                "visible": True,
                "properties": [TiledJson.prop("lit", "bool", True), TiledJson.prop("radius", "float", 96)],
            },
        }

    @staticmethod
    def sign_template() -> dict:
        """A wooden sign tile object with the text it shows, which instances place and may override."""
        return {
            "type": "template",
            "tileset": {"firstgid": 1, "source": "../tilesets/terrain.tsj"},
            "object": {
                "gid": Tilesets.SIGN + 1,
                "width": 56,
                "height": 56,
                "name": "sign",
                "type": "sign",
                "rotation": 0,
                "visible": True,
                "properties": [TiledJson.prop("text", "string", "Welcome"), TiledJson.prop("color", "color", "#ffffd54f")],
            },
        }
