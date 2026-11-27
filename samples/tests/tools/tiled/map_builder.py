"""Builds the maps of the Tiled tests in the JSON format of Tiled 1.12, with their layers and objects."""

from collections.abc import Callable
from pathlib import Path

from tiled_json import TiledJson


class MapBuilder:
    """Collects the layers and objects of one map and numbers them the way Tiled does."""

    def __init__(self, width: int, height: int, tile_width: int = 32, tile_height: int = 32, orientation: str = "orthogonal", **extra) -> None:
        self.width, self.height = width, height
        self.document = {
            "compressionlevel": -1,
            "height": height,
            "infinite": False,
            "layers": [],
            "orientation": orientation,
            "renderorder": "right-down",
            "tiledversion": TiledJson.TILED_VERSION,
            "tileheight": tile_height,
            "tilesets": [],
            "tilewidth": tile_width,
            "type": "map",
            "version": TiledJson.FORMAT_VERSION,
            "width": width,
        }
        self.document.update(extra)
        self.next_layer = 1
        self.next_object = 1

    def tileset(self, first_gid: int, source: str) -> MapBuilder:
        self.document["tilesets"].append({"firstgid": first_gid, "source": source})
        return self

    def layer(self, kind: str, name: str, **extra) -> dict:
        layer = {"id": self.next_layer, "name": name, "type": kind, "opacity": 1, "visible": True, "x": 0, "y": 0}
        layer.update(extra)
        self.next_layer += 1
        return layer

    def tiles(self, name: str, cell: Callable[[int, int], int], **extra) -> dict:
        data = [cell(column, row) for row in range(self.height) for column in range(self.width)]
        return self.layer("tilelayer", name, width=self.width, height=self.height, data=data, **extra)

    def chunked(self, name: str, chunks: list[tuple[int, int]], size: int, cell: Callable[[int, int], int], **extra) -> dict:
        """A tile layer of an infinite map, stored as square chunks whose first cells are the given positions."""
        stored = [{"data": [cell(x + column, y + row) for row in range(size) for column in range(size)], "height": size, "width": size, "x": x, "y": y} for x, y in chunks]
        left, top = min(x for x, _ in chunks), min(y for _, y in chunks)
        right, bottom = max(x for x, _ in chunks) + size, max(y for _, y in chunks) + size
        return self.layer("tilelayer", name, chunks=stored, startx=left, starty=top, width=right - left, height=bottom - top, **extra)

    def objects(self, name: str, objects: list[dict], **extra) -> dict:
        return self.layer("objectgroup", name, draworder="topdown", objects=objects, **extra)

    def image(self, name: str, image: str, width: int, height: int, **extra) -> dict:
        return self.layer("imagelayer", name, image=image, imagewidth=width, imageheight=height, **extra)

    def group(self, name: str, layers: list[dict], **extra) -> dict:
        return self.layer("group", name, layers=layers, **extra)

    def object(self, **fields) -> dict:
        result = {"id": self.next_object, "name": "", "type": "", "x": 0, "y": 0, "width": 0, "height": 0, "rotation": 0, "visible": True}
        result.update(fields)
        self.next_object += 1
        return result

    def add(self, *layers: dict) -> MapBuilder:
        self.document["layers"].extend(layers)
        return self

    def save(self, path: Path) -> None:
        self.document["nextlayerid"] = self.next_layer
        self.document["nextobjectid"] = self.next_object
        TiledJson.save(self.document, path)
