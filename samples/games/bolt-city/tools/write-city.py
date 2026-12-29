"""Writes the city into `content/`: the prefabs of the buildings and the props in `prefabs/`, a prefab with the ground of each district in `districts/`, its far view in `skyline/`, what the game knows about the streets in `data/city.json` and the map in `images/city-map.svg`.

The plan of the city is `city_plan.py`, and the same plan always writes the same files. Run it from the repository with `uv run samples/games/bolt-city/tools/write-city.py`, after `write-buildings.py` and `write-props.py` wrote the models it places.
"""

import json
import math
from pathlib import Path
from typing import ClassVar

from city_ground import CityGround
from city_plan import CityPlan
from city_skyline import CitySkyline

from haylen_art.color_mesh import ColorMesh


class CityWriter:
    """Writes the files of the city from its plan."""

    # The friction of dry asphalt, which gives the tires of the cars their whole grip.
    ASPHALT: ClassVar[float] = 1.0

    CONTENT = Path(__file__).resolve().parents[1] / "content"

    # The solid shapes of the props, each a shape, a size and the height of its middle, as wide as what one sees at the height of a car, such as the pole of a lamp and not its foot.
    SOLIDS: ClassVar[dict[str, tuple]] = {
        "oak": ("cylinder", (0.5, 3.0, 0.5), 1.5),
        "cypress": ("cylinder", (0.7, 4.0, 0.7), 2.0),
        "palm": ("cylinder", (0.4, 4.6, 0.4), 2.3),
        "lamp": ("cylinder", (0.16, 5.0, 0.16), 2.5),
        "signal": ("cylinder", (0.16, 3.9, 0.16), 1.95),
        "bench": ("box", (1.9, 0.5, 0.5), 0.25),
        "hydrant": ("cylinder", (0.4, 0.8, 0.4), 0.4),
        "mailbox": ("box", (0.56, 1.2, 0.5), 0.6),
        "planter": ("box", (1.8, 0.6, 0.6), 0.3),
        "bollard": ("cylinder", (0.34, 0.8, 0.34), 0.4),
        "parasol": ("cylinder", (0.12, 2.4, 0.12), 1.2),
        "kiosk": ("box", (3.2, 3.0, 2.6), 1.5),
        "fountain": ("cylinder", (6.0, 0.8, 6.0), 0.4),
        "relay": ("cylinder", (3.6, 12.0, 3.6), 6.0),
        "bandstand": ("cylinder", (8.8, 0.92, 8.8), 0.46),
    }

    # What a car knocks over, each a shape, a size, a mass and the height of the middle of its model.
    LOOSE: ClassVar[dict[str, tuple]] = {
        "crate": ("box", (1.0, 1.0, 1.0), 30.0, 0.5),
        "barrel": ("cylinder", (0.62, 0.91, 0.62), 40.0, 0.455),
        "bin": ("cylinder", (0.64, 1.02, 0.64), 18.0, 0.51),
    }
    PLAIN = ("bush",)
    CONTAINERS: ClassVar[dict[str, tuple]] = {"coral": (0.95, 0.45, 0.42), "teal": (0.13, 0.55, 0.60), "yellow": (1.0, 0.76, 0.22), "sky": (0.55, 0.77, 0.92)}
    LIGHT = (0.0, 4.7, 1.15)
    LANDMARK = (1.0, 0.76, 0.22)

    def __init__(self) -> None:
        self.plan = CityPlan()

    def write(self, path: str, data: str | bytes) -> None:
        file = CityWriter.CONTENT / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(data.encode() if isinstance(data, str) else data)
        print(f"Wrote `{path}` in {file.stat().st_size} bytes.")

    def write_json(self, path: str, value: dict) -> None:
        self.write(path, json.dumps(value, separators=(",", ":")) + "\n")

    @staticmethod
    def rounded(values: tuple) -> list:
        return [round(value, 4) for value in values]

    @staticmethod
    def turn(yaw: float) -> list:
        """Returns the rotation of a node turned around `y`."""
        return CityWriter.rounded((0.0, math.sin(yaw / 2), 0.0, math.cos(yaw / 2)))

    # The prefabs.

    @staticmethod
    def solid(name: str, shape: dict, friction: float = 0.3) -> dict:
        """Returns a node with a static body. A wall keeps the low friction that lets a car slide along it, and the ground names its own."""
        node = {
            "name": name,
            "position": CityWriter.rounded(shape["position"]),
            "components": {"body3d": {"type": "static", "shape": shape["shape"], "size": CityWriter.rounded(shape["size"]), "friction": friction}},
        }
        if "rotation" in shape:
            node["rotation"] = CityWriter.rounded(shape["rotation"])
        return node

    def write_buildings(self) -> None:
        known = {variant: kind for kind in CityPlan.BUILDINGS for variant in CityPlan.VARIANTS.get(kind, (kind,))}
        for name, kind in known.items():
            walls = [CityWriter.solid(f"wall-{index + 1}", {"shape": "box", "size": size, "position": place}) for index, (size, place) in enumerate(CityPlan.BUILDINGS[kind]["boxes"])]
            self.write_json(f"prefabs/buildings/{name}.prefab", {"dimension": 3, "name": name, "prefab": f"models/buildings/{name}.glb", "children": walls})
        for name in ("relay", "bandstand"):
            self.write_prop("buildings", name)

    def write_props(self) -> None:
        for name in CityWriter.SOLIDS:
            if name not in ("relay", "bandstand"):
                self.write_prop("props", name)
        for name in CityWriter.PLAIN:
            self.write_json(f"prefabs/props/{name}.prefab", {"dimension": 3, "name": name, "prefab": f"models/props/{name}.glb"})
        self.write_json(
            "prefabs/props/boat.prefab", {"dimension": 3, "name": "boat", "prefab": "models/props/boat.glb", "components": {"body3d": {"type": "kinematic", "shape": "box", "size": [2.6, 1.4, 5.8]}}}
        )

        # The containers share one model, whose walls take the tint of each prefab.
        for name, (red, green, blue) in CityWriter.CONTAINERS.items():
            wall = CityWriter.solid("wall-1", {"shape": "box", "size": (2.5, 2.6, 6.0), "position": (0.0, 1.3, 0.0)})
            tint = {"Container": {"components": {"mesh3d": {"tint": CityWriter.hex((red, green, blue))}}}}
            self.write_json(f"prefabs/props/container-{name}.prefab", {"dimension": 3, "name": f"container-{name}", "prefab": "models/props/container.glb", "nodes": tint, "children": [wall]})

        # The body of a loose prop is at its root, and its model hangs under it by half its height.
        for name, (shape, size, mass, middle) in CityWriter.LOOSE.items():
            body = {"type": "dynamic", "shape": shape, "size": list(size), "mass": mass, "friction": 0.6}
            model = {"name": "model", "prefab": f"models/props/{name}.glb", "position": [0, -middle, 0]}
            self.write_json(f"prefabs/props/{name}.prefab", {"dimension": 3, "name": name, "components": {"body3d": body}, "children": [model]})

    def write_prop(self, folder: str, name: str) -> None:
        shape, size, middle = CityWriter.SOLIDS[name]
        prefab = {"dimension": 3, "name": name, "prefab": f"models/{folder}/{name}.glb", "children": [CityWriter.solid("wall-1", {"shape": shape, "size": size, "position": (0.0, middle, 0.0)})]}
        if name == "lamp":
            light = {"type": "point", "color": CityWriter.hex((1.0, 0.82, 0.55)), "intensity": 60, "range": 14, "visible": False}
            prefab["children"].append({"name": "light", "tags": ["lamp"], "position": list(CityWriter.LIGHT), "components": {"light3d": light}})
        self.write_json(f"prefabs/{folder}/{name}.prefab", prefab)

    # The districts.

    def write_district(self, district: str) -> None:
        ground = CityGround(self.plan, district)
        self.write(f"districts/{district}/ground.glb", ground.near().glb("Ground"))
        bodies = [CityWriter.solid(f"ground-{index + 1}", shape, CityWriter.ASPHALT) for index, shape in enumerate(ground.bodies())]
        children = [{"name": "ground", "prefab": f"districts/{district}/ground.glb", "nodes": CityWriter.unshadowed("Ground"), "children": bodies}]
        for item in self.plan.placed[district]:
            node = {"name": item["name"], "prefab": f"prefabs/{item['prefab']}.prefab", "position": CityWriter.rounded(item["position"])}
            if item["yaw"]:
                node["rotation"] = CityWriter.turn(item["yaw"])
            if item["tags"]:
                node["tags"] = list(item["tags"])
            children.append(node)
        self.write_json(f"districts/{district}/{district}.prefab", {"dimension": 3, "name": district, "children": children})
        self.write(f"skyline/{district}.glb", CitySkyline(self.plan, district).build().glb("Skyline"))
        self.write_json(f"skyline/{district}.prefab", {"dimension": 3, "name": f"{district}-skyline", "prefab": f"skyline/{district}.glb", "nodes": CityWriter.unshadowed("Skyline")})

    @staticmethod
    def unshadowed(node: str) -> dict:
        """Returns the change of a model whose mesh casts no shadow: the ground, which has nothing under it, and a skyline, which stands farther away than the shadows reach."""
        return {node: {"components": {"mesh3d": {"castsShadows": False}}}}

    # The data of the game.

    def write_data(self) -> None:
        """Writes what the game knows about the city: its lanes, where people walk, the solid places, the robots and the places of the missions."""
        walks = [[*box, CityPlan.CURB] for box, cover, walk in self.plan.slabs() if walk and cover != "grass"]
        cells = {}
        for name, (x, z) in CityPlan.DISTRICTS.items():
            reach = CityPlan.BEACH_END if name == "park" else CityPlan.LAND + CityPlan.RAMP[0]
            low, high = [min(0.0, math.copysign(reach, side)) - 4.0 for side in (x, z)], [max(0.0, math.copysign(reach, side)) + 4.0 for side in (x, z)]
            cells[name] = {"min": [low[0], -5.2, low[1]], "max": [high[0], 50.0, high[1]]}
        data = {
            "lanes": [
                {"from": CityWriter.rounded(lane["from"]), "to": CityWriter.rounded(lane["to"]), "crossing": list(lane["end"]), "next": [index + 1 for index in lane["next"]]}
                for lane in self.plan.lanes
            ],
            "walks": walks,
            "crosswalks": [[round(value, 2) for value in box[:4]] for box in self.plan.crosswalks()],
            "solids": [{"x": round(x, 2), "z": round(z, 2), "halfX": round(half_x, 2), "halfZ": round(half_z, 2), "height": round(height, 2)} for x, z, half_x, half_z, height, _ in self.plan.solids],
            "patrols": [{"kind": kind, "points": [CityWriter.rounded(point) for point in points]} for kind, points in self.plan.patrols],
            "marks": {name: {key: CityWriter.rounded(place) for key, place in marks.items()} for name, marks in self.plan.marks.items()},
            "hills": [list(hill) for hill in CityPlan.HILLS],
            "pond": list(CityPlan.POND),
            "cells": cells,
        }
        self.write_json("data/city.json", data)

    # The map.

    @staticmethod
    def hex(color: tuple) -> str:
        return "#" + "".join(f"{round(value * 255):02X}" for value in color)

    @staticmethod
    def rect(box: tuple, color: tuple, radius: float = 0.0) -> str:
        x0, z0, x1, z1 = (round(value, 1) for value in box)
        return f'<rect x="{x0:g}" y="{z0:g}" width="{x1 - x0:g}" height="{z1 - z0:g}" rx="{radius:g}" fill="{CityWriter.hex(color)}"/>'

    def write_map(self) -> None:
        """Writes the map with north up, one unit for each meter, around the middle of the city."""
        size = 2 * 340
        shapes = [CityWriter.rect((-340, -340, 340, 340), CityGround.WATER), CityWriter.rect((-244, -244, 244, 244), (0.60, 0.61, 0.70))]
        slabs = sorted(self.plan.slabs(), key=lambda slab: slab[2])
        for box, cover, walk in slabs:
            shapes.append(CityWriter.rect(box, CityGround.COVERS[cover][0], 3.0 if walk else 0.0))
        for box, _, _, high, cover in CityPlan.slopes():
            if high == CityPlan.FLOOR:
                x0, z0, x1, z1 = box
                shapes.append(CityWriter.rect((x0, z0, min(x1, 284.0), min(z1, 284.0)), CityGround.COVERS[cover][1]))
        shapes.append(CityWriter.rect((84.0, 149.0, 236.0, 155.0), CityGround.PATH))
        shapes.append(CityWriter.rect((159.0, 84.0, 165.0, 236.0), CityGround.PATH))
        shapes.append(CityWriter.rect(CityPlan.POND, CityGround.WATER, 8.0))
        for x, z, half_x, half_z, _, kind in self.plan.solids:
            color = CityPlan.BUILDINGS[kind]["color"] if kind in CityPlan.BUILDINGS else CityWriter.LANDMARK
            shapes.append(CityWriter.rect((x - half_x, z - half_z, x + half_x, z + half_z), ColorMesh.blend(color, (0.55, 0.52, 0.66), 0.35), 1.5))
        body = "\n    ".join(shapes)
        self.write("images/city-map.svg", f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-340 -340 {size} {size}" width="1024" height="1024">\n    {body}\n</svg>\n')

    @staticmethod
    def main() -> None:
        writer = CityWriter()
        writer.write_buildings()
        writer.write_props()
        for district in CityPlan.DISTRICTS:
            writer.write_district(district)
        writer.write_data()
        writer.write_map()


if __name__ == "__main__":
    CityWriter.main()
