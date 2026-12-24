"""Builds the room of the baked light test: a room with its front open, a wall of bricks with a normal map under a lamp, a window that the sun shines through, a crate and a table with a polished globe.

Run it from the repository with `uv run samples/tests/tools/graphics-3d/write-brick-room.py`. It writes the model `brick-room.glb`, and the command that it prints bakes the light of the room into `brick-room-lit.glb`.
"""

import math
from pathlib import Path

import numpy

from haylen_art.gltf_builder import GltfBuilder
from haylen_art.mesh_shape import MeshShape
from haylen_art.png_image import Image
from haylen_art.srgb import Srgb
from haylen_art.vector_math import VectorMath


class BrickRoom:
    """The meshes, the maps and the lights of the room, in meters with its floor at `y` 0 and its open front along `z`."""

    CONTENT = Path(__file__).resolve().parents[2] / "content"
    MODEL = "graphics-3d/brick-room.glb"
    SEED = 11

    # The options of the bake, whose sky is the one that the test shows outside the room.
    BAKE = "--sky-color '#CFE2F5' --sky-intensity 2.4 --mixed Sun --moving Globe --room Room --directional --bicubic --light-probes --reflection-probes"

    # The inside of the room from its lower to its upper corner, and the thickness of its walls.
    LOWER = (-2.0, 0.0, -1.5)
    UPPER = (2.0, 2.6, 1.5)
    WALL = 0.12

    # The window of the left wall from its lower to its upper corner along `y` and `z`, and the width of the bars that cross it.
    WINDOW_LOWER = (0.8, -0.95)
    WINDOW_UPPER = (2.15, 0.65)
    BAR = 0.07

    # The direction that the sun shines along, and the lights in the units of glTF, the sun in lux and the lamp in candela.
    SUN_DIRECTION = (0.72, -0.62, 0.2)
    SUN_INTENSITY = 14.0
    SUN_COLOR = (1.0, 0.93, 0.8)
    LAMP_PLACE = (0.85, 2.27, -1.2)
    LAMP_DIRECTION = (0.0, -1.0, -0.12)
    LAMP_INTENSITY = 20.0
    LAMP_COLOR = (1.0, 0.80, 0.55)
    LAMP_CONE = (0.25, 0.95)

    # The bricks of one meter of the wall, their mortar in meters and the depth of the mortar under the face of a brick.
    BRICK_SIDE = 512
    BRICK_COLUMNS = 4
    BRICK_ROWS = 8
    MORTAR = 0.014
    BRICK_DEPTH = 0.012
    BRICK_COLORS = ((0.72, 0.36, 0.26), (0.66, 0.31, 0.23), (0.78, 0.43, 0.31), (0.62, 0.33, 0.27), (0.74, 0.39, 0.25))
    MORTAR_COLOR = (0.78, 0.73, 0.66)

    # The plain materials by name: the color in sRGB, the roughness and the metalness.
    MATERIALS = (
        ("Plaster", (0.91, 0.88, 0.82), 0.9, 0.0),
        ("Red Paint", (0.82, 0.33, 0.26), 0.85, 0.0),
        ("Floor", (0.72, 0.55, 0.38), 0.32, 0.0),
        ("Wood", (0.69, 0.48, 0.27), 0.65, 0.0),
        ("Metal", (0.90, 0.88, 0.84), 0.12, 1.0),
        ("Shade", (0.20, 0.24, 0.32), 0.5, 0.0),
    )

    def __init__(self) -> None:
        self.builder = GltfBuilder()
        self.builder.document["asset"]["generator"] = "Haylen test project"
        self.materials = {name: self.add_material(name, color, roughness, metallic) for name, color, roughness, metallic in BrickRoom.MATERIALS}
        self.add_glow()
        self.add_bricks()

    @staticmethod
    def smooth(value: numpy.ndarray, start: float, end: float) -> numpy.ndarray:
        share = numpy.clip((value - start) / (end - start), 0, 1)
        return share * share * (3 - 2 * share)

    @staticmethod
    def bricks() -> tuple[numpy.ndarray, numpy.ndarray]:
        """The colors of a wall of bricks in a running bond, which repeats, and its heights in meters, as rows from the top down."""
        random = numpy.random.default_rng(BrickRoom.SEED)
        axis = (numpy.arange(BrickRoom.BRICK_SIDE) + 0.5) / BrickRoom.BRICK_SIDE
        across, down = numpy.meshgrid(axis, axis)
        row = numpy.floor(down * BrickRoom.BRICK_ROWS).astype(int)
        shifted = across * BrickRoom.BRICK_COLUMNS + 0.5 * (row % 2)
        column = numpy.floor(shifted).astype(int) % BrickRoom.BRICK_COLUMNS

        # The distance of each pixel from the edge of its brick in meters, along both axes.
        width, height = 1 / BrickRoom.BRICK_COLUMNS, 1 / BrickRoom.BRICK_ROWS
        side = (0.5 - numpy.abs(shifted % 1 - 0.5)) * width
        end = (0.5 - numpy.abs(down * BrickRoom.BRICK_ROWS % 1 - 0.5)) * height
        corner = 0.012
        inside = numpy.minimum(numpy.minimum(side, end), corner + numpy.minimum(side - corner, end - corner))
        rounded = numpy.where((side < corner * 2) & (end < corner * 2), corner * 2 - numpy.hypot(corner * 2 - side, corner * 2 - end), inside)
        face = BrickRoom.smooth(rounded, BrickRoom.MORTAR * 0.4, BrickRoom.MORTAR * 1.3)

        # Each brick has a color and a level of its own, and a soft grain that repeats with the wall.
        count = (BrickRoom.BRICK_ROWS, BrickRoom.BRICK_COLUMNS)
        tone = numpy.array(BrickRoom.BRICK_COLORS)[random.integers(0, len(BrickRoom.BRICK_COLORS), count)][row, column]
        level = random.uniform(0.75, 1.0, count)[row, column]
        grain = numpy.zeros_like(across)
        for _ in range(48):
            waves = random.integers(-22, 23, 2)
            grain += numpy.sin(2 * numpy.pi * (waves[0] * across + waves[1] * down + random.random()))
        grain /= numpy.abs(grain).max()
        colors = numpy.array(BrickRoom.MORTAR_COLOR) * (1 - face[..., None]) + tone * (1 + 0.07 * grain[..., None]) * face[..., None]
        heights = BrickRoom.BRICK_DEPTH * face * level + 0.0012 * grain * face
        return colors, heights

    @staticmethod
    def normals(heights: numpy.ndarray) -> numpy.ndarray:
        """The normals of the heights of one meter as colors, with green upward as glTF keeps them."""
        step = 2 / heights.shape[0]
        right = (numpy.roll(heights, -1, axis=1) - numpy.roll(heights, 1, axis=1)) / step
        down = (numpy.roll(heights, -1, axis=0) - numpy.roll(heights, 1, axis=0)) / step
        normal = numpy.stack((-right, down, numpy.ones_like(right)), axis=2)
        return normal / numpy.linalg.norm(normal, axis=2, keepdims=True) * 0.5 + 0.5

    @staticmethod
    def picture(values: numpy.ndarray) -> bytes:
        """The PNG file of an array of colors from 0 to 1."""
        pixels = numpy.full((*values.shape[:2], 4), 255, dtype=numpy.uint8)
        pixels[..., :3] = numpy.round(numpy.clip(values, 0, 1) * 255)
        return Image(values.shape[1], values.shape[0], bytearray(pixels.tobytes())).encode()

    @staticmethod
    def slab(lower: tuple, upper: tuple) -> dict:
        """Returns a box between two corners, whose texture coordinates repeat with each meter of its faces and continue from one box to the next."""
        mesh = MeshShape.empty()
        (x0, y0, z0), (x1, y1, z1) = lower, upper
        MeshShape.polygon(mesh, [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)])
        MeshShape.polygon(mesh, [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)])
        MeshShape.polygon(mesh, [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)])
        MeshShape.polygon(mesh, [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)])
        MeshShape.polygon(mesh, [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)])
        MeshShape.polygon(mesh, [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)])
        return mesh

    @staticmethod
    def toward(direction: tuple) -> list:
        """Returns the rotation that turns the negative `z` axis, along which the lights of glTF shine, to a direction."""
        x, y, z = VectorMath.normalize(direction)
        turn = VectorMath.normalize((y, -x, 0.0)) if math.hypot(x, y) > 1e-6 else (0.0, 1.0, 0.0)
        half = math.acos(max(-1.0, min(1.0, -z))) / 2
        return [*(component * math.sin(half) for component in turn), math.cos(half)]

    def add_material(self, name: str, color: tuple, roughness: float, metallic: float) -> int:
        surface = {"baseColorFactor": [*Srgb.linear_color(color)[:3], 1.0], "roughnessFactor": roughness, "metallicFactor": metallic}
        return self.builder.add("materials", {"name": name, "pbrMetallicRoughness": surface})

    def add_glow(self) -> None:
        """Adds the material of the bulb of the lamp."""
        strength = {"KHR_materials_emissive_strength": {"emissiveStrength": 9.0}}
        surface = {"baseColorFactor": [0.1, 0.1, 0.1, 1.0], "metallicFactor": 0.0}
        self.materials["Glow"] = self.builder.add("materials", {"name": "Glow", "pbrMetallicRoughness": surface, "emissiveFactor": list(BrickRoom.LAMP_COLOR), "extensions": strength})

    def add_bricks(self) -> None:
        """Adds the material of the bricks with its color and its normal map."""
        colors, heights = BrickRoom.bricks()
        textures = [self.builder.add("textures", {"source": self.builder.image(BrickRoom.picture(values), "image/png")}) for values in (colors, BrickRoom.normals(heights))]
        surface = {"baseColorTexture": {"index": textures[0]}, "roughnessFactor": 0.9, "metallicFactor": 0.0}
        self.materials["Bricks"] = self.builder.add("materials", {"name": "Bricks", "pbrMetallicRoughness": surface, "normalTexture": {"index": textures[1]}})

    def add_node(self, name: str, parts: list, place: tuple = (0.0, 0.0, 0.0)) -> int:
        """Adds a node with a mesh of one primitive for each pair of a material and a shape."""
        primitives = []
        for material, shape in parts:
            attributes = {
                "POSITION": self.builder.accessor(shape["positions"], "float", "VEC3"),
                "NORMAL": self.builder.accessor(shape["normals"], "float", "VEC3", bounds=False),
                "TEXCOORD_0": self.builder.accessor(shape["uvs"], "float", "VEC2", bounds=False),
            }
            primitives.append({"attributes": attributes, "indices": self.builder.accessor(shape["indices"], "unsignedShort", "SCALAR"), "material": self.materials[material]})
        mesh = self.builder.add("meshes", {"name": name, "primitives": primitives})
        return self.builder.add("nodes", {"name": name, "mesh": mesh, "translation": list(place)})

    def add_light(self, name: str, light: dict, direction: tuple, place: tuple = (0.0, 0.0, 0.0)) -> int:
        lights = self.builder.document.setdefault("extensions", {}).setdefault("KHR_lights_punctual", {"lights": []})["lights"]
        lights.append({"name": name, **light})
        return self.builder.add("nodes", {"name": name, "translation": list(place), "rotation": BrickRoom.toward(direction), "extensions": {"KHR_lights_punctual": {"light": len(lights) - 1}}})

    def add_walls(self) -> list:
        """Adds the floor, the ceiling and the walls, with the window of the left one and the bars that cross it."""
        (x0, y0, z0), (x1, y1, z1), wall = BrickRoom.LOWER, BrickRoom.UPPER, BrickRoom.WALL
        (sill, near), (head, far) = BrickRoom.WINDOW_LOWER, BrickRoom.WINDOW_UPPER
        left = x0 - wall
        plaster = MeshShape.merge(
            BrickRoom.slab((left, y0, z0), (x0, sill, z1)),
            BrickRoom.slab((left, head, z0), (x0, y1, z1)),
            BrickRoom.slab((left, sill, z0), (x0, head, near)),
            BrickRoom.slab((left, sill, far), (x0, head, z1)),
        )
        middle, half = ((sill + head) / 2, (near + far) / 2), BrickRoom.BAR / 2
        depth = (left + 0.03, x0 - 0.03)
        bars = MeshShape.merge(
            BrickRoom.slab((depth[0], middle[0] - half, near), (depth[1], middle[0] + half, far)),
            BrickRoom.slab((depth[0] + 0.005, sill, middle[1] - half), (depth[1] - 0.005, head, middle[1] + half)),
        )
        return [
            self.add_node("Floor", [("Floor", BrickRoom.slab((left, y0 - wall, z0 - wall), (x1 + wall, y0, z1)))]),
            self.add_node("Ceiling", [("Plaster", BrickRoom.slab((left, y1, z0 - wall), (x1 + wall, y1 + wall, z1)))]),
            self.add_node("Left Wall", [("Plaster", plaster)]),
            self.add_node("Window Bars", [("Wood", bars)]),
            self.add_node("Right Wall", [("Red Paint", BrickRoom.slab((x1, y0, z0), (x1 + wall, y1, z1)))]),
            self.add_node("Brick Wall", [("Bricks", BrickRoom.slab((left, y0, z0 - wall), (x1 + wall, y1, z0)))]),
        ]

    def add_things(self) -> list:
        """Adds the crate, the table, the globe that the app may move and the lamp over the bricks."""
        crate = MeshShape.place(MeshShape.rounded_box((0.6, 0.6, 0.6), 0.03, 3), (0.0, 0.3, 0.0), yaw=0.35)
        top = MeshShape.place(MeshShape.rounded_box((0.9, 0.06, 0.6), 0.02, 3), (0.0, 0.67, 0.0))
        legs = [MeshShape.place(MeshShape.cylinder(0.03, 0.65, 16), (x, 0.0, z)) for x in (-0.38, 0.38) for z in (-0.23, 0.23)]
        shade = MeshShape.cylinder(0.13, 0.16, 32, 0.05)
        arm = BrickRoom.slab((-0.015, 0.1, -0.3), (0.015, 0.13, -0.04))
        bulb = MeshShape.place(MeshShape.cylinder(0.1, 0.01, 32), (0.0, -0.012, 0.0))
        lamp = (BrickRoom.LAMP_PLACE[0], BrickRoom.LAMP_PLACE[1] + 0.05, BrickRoom.LAMP_PLACE[2])
        return [
            self.add_node("Crate", [("Wood", crate)], (-1.35, 0.0, -0.95)),
            self.add_node("Table", [("Wood", MeshShape.merge(top, *legs))], (1.25, 0.0, -0.95)),
            self.add_node("Globe", [("Metal", MeshShape.sphere(0.2, 32, 48))], (1.25, 0.9, -0.95)),
            self.add_node("Lamp Shade", [("Shade", MeshShape.merge(shade, arm)), ("Glow", bulb)], lamp),
        ]

    def write(self) -> None:
        room = self.builder.add("nodes", {"name": "Room", "children": self.add_walls() + self.add_things()})
        sun = self.add_light("Sun", {"type": "directional", "color": list(BrickRoom.SUN_COLOR), "intensity": BrickRoom.SUN_INTENSITY}, BrickRoom.SUN_DIRECTION, (-3.0, 3.0, 0.0))
        cone = {"innerConeAngle": BrickRoom.LAMP_CONE[0], "outerConeAngle": BrickRoom.LAMP_CONE[1]}
        lamp = self.add_light("Lamp", {"type": "spot", "color": list(BrickRoom.LAMP_COLOR), "intensity": BrickRoom.LAMP_INTENSITY, "spot": cone}, BrickRoom.LAMP_DIRECTION, BrickRoom.LAMP_PLACE)
        self.builder.add("scenes", {"name": "Brick Room", "nodes": [room, sun, lamp]})
        self.builder.document["scene"] = 0
        self.builder.document["extensionsUsed"] = ["KHR_lights_punctual", "KHR_materials_emissive_strength"]
        path = BrickRoom.CONTENT / BrickRoom.MODEL
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(self.builder.glb())

    @staticmethod
    def main() -> None:
        BrickRoom().write()
        print(f"Wrote `{BrickRoom.CONTENT / BrickRoom.MODEL}`.")
        print(f'Bake it with "./haylen app bake lightmaps samples/tests --model {BrickRoom.MODEL} {BrickRoom.BAKE}".')


if __name__ == "__main__":
    BrickRoom.main()
