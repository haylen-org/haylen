"""Builds documents in the JSON format of Tiled 1.12: properties, tilesets, collision shapes and animations, and saves them."""

import json
from pathlib import Path


class TiledJson:
    """The parts of the documents of Tiled 1.12 that maps, tilesets and templates share."""

    TILED_VERSION = "1.12.0"
    FORMAT_VERSION = "1.12"

    @staticmethod
    def prop(name: str, kind: str, value, property_type: str | None = None) -> dict:
        result = {"name": name, "type": kind, "value": value}
        if property_type:
            result["propertytype"] = property_type
        return result

    @staticmethod
    def item(kind: str, value) -> dict:
        """An item of a list property, which carries its own type."""
        return {"type": kind, "value": value}

    @staticmethod
    def save(document: dict, path: Path) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(document, indent=1) + "\n", encoding="utf-8")

    @staticmethod
    def tileset(name: str, image: str, image_width: int, image_height: int, tile_width: int, tile_height: int, tiles: list[dict] | None = None, margin: int = 0, spacing: int = 0, **extra) -> dict:
        columns = (image_width - 2 * margin + spacing) // (tile_width + spacing)
        rows = (image_height - 2 * margin + spacing) // (tile_height + spacing)
        document = {
            "columns": columns,
            "image": image,
            "imageheight": image_height,
            "imagewidth": image_width,
            "margin": margin,
            "name": name,
            "spacing": spacing,
            "tilecount": columns * rows,
            "tiledversion": TiledJson.TILED_VERSION,
            "tileheight": tile_height,
            "tilewidth": tile_width,
            "type": "tileset",
            "version": TiledJson.FORMAT_VERSION,
        }
        if tiles:
            document["tiles"] = tiles
        document.update(extra)
        return document

    @staticmethod
    def collision(*objects: dict) -> dict:
        """The collision shapes of a tile, as Tiled stores them in the object group of the tile."""
        numbered = []
        for index, shape in enumerate(objects, start=1):
            entry = {"id": index, "name": "", "type": "", "rotation": 0, "visible": True, "x": 0, "y": 0, "width": 0, "height": 0}
            entry.update(shape)
            numbered.append(entry)
        return {"draworder": "index", "name": "", "objects": numbered, "opacity": 1, "type": "objectgroup", "visible": True, "x": 0, "y": 0}

    @staticmethod
    def animation(first: int, count: int, milliseconds: int) -> list[dict]:
        return [{"duration": milliseconds, "tileid": first + frame} for frame in range(count)]
