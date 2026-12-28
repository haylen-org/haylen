"""Writes the glTF files of the tests of 3D models into `content/models-3d/`, made for the project in the chunky toy style of the samples.

The files are a cottage as a GLB file and as a `.gltf` file with its buffer and its roof texture beside it, a grid of spheres from smooth to rough and from plastic to metal, blocks that show the samplers of their textures and a WebP texture, a campsite with the cameras and the lights of its file, a crane whose parts hang from each other, a windmill and a sheep with the animations of their file, a cottage whose behavior graph opens its door, lights its lamp and turns its weather vane, a television and a crank theater whose screens play the clip of the video tests, three boards whose pictures procedural graphs paint, a music chest whose lid muffles its song, four glazed vases with fluted bellies whose fine patterns and relief stream as the camera comes near, and the broken files that the reader refuses. The tool encodes the WebP image itself as lossless WebP, whose channels each take at most two values, so each one is a simple prefix code of WebP. Run it from the repository with `uv run samples/tests/tools/models-3d/write-models.py`. The same run always writes the same files.
"""

import itertools
import json
import math
import struct
from pathlib import Path
from typing import ClassVar

import numpy

from haylen_art.gltf_builder import GltfBuilder
from haylen_art.gltf_scene import GltfScene
from haylen_art.mesh_shape import MeshShape
from haylen_art.png_image import Image
from haylen_art.srgb import Srgb
from haylen_art.toy_parts import ToyParts
from haylen_art.vector_math import VectorMath


class ModelFiles:
    """Builds the meshes, the materials, the nodes, the images and the animations of the models of the tests and writes their files."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "models-3d"
    # The numbers of the filters and the wraps of the samplers of glTF.
    NEAREST = 9728
    LINEAR = 9729
    LINEAR_MIPMAP_LINEAR = 9987
    CLAMP = 33071
    MIRROR = 33648
    REPEAT = 10497
    # The types of the values of a behavior graph, in the order of the list of types that the graph writes, and the outputs of the operations that hear a press and a pointer.
    BEHAVIOR_TYPES = ("bool", "int", "float", "float2", "float3", "float4", "ref")
    BEHAVIOR_OUTPUTS: ClassVar[dict[str, dict[str, str]]] = {
        "event/onSelect": {"selectedNode": "ref", "controllerIndex": "int", "selectionPoint": "float3", "selectionRayOrigin": "float3", "event": "ref"},
        "event/onHoverIn": {"hoveredNode": "ref", "controllerIndex": "int", "event": "ref"},
        "event/onHoverOut": {"hoveredNode": "ref", "controllerIndex": "int", "event": "ref"},
    }
    # The values that an operation of an extension reads, and the extension that defines each operation outside `KHR_interactivity`.
    BEHAVIOR_INPUTS: ClassVar[dict[str, dict[str, str]]] = {"bell/ring": {"open": "bool"}}
    BEHAVIOR_EXTENSIONS: ClassVar[dict[str, str]] = {
        "event/onSelect": "KHR_node_selectability",
        "event/onHoverIn": "KHR_node_hoverability",
        "event/onHoverOut": "KHR_node_hoverability",
        "bell/ring": "SAMPLE_bell",
    }
    # The two values that each channel of the WebP image takes, and its colors by letter.
    WEBP_COLORS: ClassVar[dict[str, tuple[int, int, int]]] = {
        "s": (60, 200, 230),
        "y": (240, 200, 70),
        "r": (240, 90, 70),
        "w": (240, 200, 230),
        "d": (60, 90, 70),
        "m": (240, 90, 230),
    }
    # The vases: the name, the radii and the heights of the profile from the foot to the rim in meters, the count and the depth of the flutes of the belly, and the colors of the glaze, of the pattern and of the trim.
    VASES = (
        ("Amphora", ((0.2, 0.0), (0.21, 0.05), (0.15, 0.13), (0.3, 0.36), (0.4, 0.62), (0.34, 0.86), (0.16, 1.02), (0.14, 1.16), (0.21, 1.25)), 16, 0.05, ("#2F8F8A", "#F6E7C8", "#D9A441")),
        ("Gourd", ((0.22, 0.0), (0.23, 0.05), (0.3, 0.18), (0.38, 0.38), (0.3, 0.58), (0.2, 0.7), (0.26, 0.86), (0.2, 1.02), (0.13, 1.12)), 10, 0.09, ("#E8674A", "#FFC93C", "#2B4C7E")),
        ("Trumpet", ((0.26, 0.0), (0.26, 0.06), (0.17, 0.16), (0.15, 0.4), (0.17, 0.66), (0.2, 0.86), (0.25, 1.04), (0.32, 1.18), (0.4, 1.27)), 20, 0.06, ("#F6E7C8", "#2B4C7E", "#E8674A")),
        ("Jar", ((0.24, 0.0), (0.26, 0.05), (0.33, 0.16), (0.42, 0.36), (0.44, 0.58), (0.36, 0.78), (0.22, 0.9), (0.2, 0.98), (0.26, 1.05)), 8, 0.07, ("#2B4C7E", "#7BC74D", "#F6E7C8")),
    )
    VASE_RINGS = 60
    VASE_SEGMENTS = 80
    VASE_TEXELS = 512

    @staticmethod
    def picture(width: int, height: int, paint: object) -> Image:
        """Returns an opaque image whose pixels the function `paint` gives as red, green and blue from their place."""
        image = Image.blank(width, height)
        for y in range(height):
            for x in range(width):
                start = (y * width + x) * 4
                image.pixels[start : start + 4] = bytes((*paint(x, y), 255))
        return image

    @staticmethod
    def roof_pixel(x: int, y: int) -> tuple:
        """Returns a pixel of the roof tiles: terracotta shingles in rows of 16 pixels, each row shifted by half a shingle, with a light top and a dark rounded edge."""
        row = y // 16
        local_x = (x + (8 if row % 2 else 0)) % 16
        local_y = y % 16
        edge = 12 + round(3 * math.sqrt(max(0.0, 1 - ((local_x - 7.5) / 8) ** 2)))
        if local_y >= edge or local_x == 0:
            return (150, 58, 44)
        if local_y < 3:
            return (238, 128, 98)
        return (217, 91, 67)

    @staticmethod
    def roof_tiles() -> bytes:
        return ModelFiles.picture(64, 64, ModelFiles.roof_pixel).encode()

    @staticmethod
    def flower_pixel(x: int, y: int) -> tuple:
        """Returns a pixel of the flower tile: a flower with four petals on grass, pixel art that shows each texel under the filter `nearest`."""
        for dx, dy in ((-3, 0), (3, 0), (0, -3), (0, 3)):
            if (x - 7.5 - dx) ** 2 + (y - 6.5 - dy) ** 2 <= 4.5:
                return (255, 236, 244)
        if (x - 7.5) ** 2 + (y - 6.5) ** 2 <= 2.5:
            return (255, 205, 60)
        if x in (7, 8) and y >= 11:
            return (46, 122, 60)
        if (x + 2 * y) % 7 == 0 and y > 11:
            return (70, 150, 70)
        return (93, 187, 99)

    @staticmethod
    def flower_tile() -> bytes:
        return ModelFiles.picture(16, 16, ModelFiles.flower_pixel).encode()

    @staticmethod
    def fallback_pixel(x: int, y: int) -> tuple:
        """Returns a pixel of the PNG that a reader without WebP takes: a plain gray checker."""
        return (150, 150, 158) if (x // 8 + y // 8) % 2 == 0 else (110, 110, 118)

    @staticmethod
    def fallback_tile() -> bytes:
        return ModelFiles.picture(32, 32, ModelFiles.fallback_pixel).encode()

    @staticmethod
    def test_card_pixel(x: int, y: int) -> tuple:
        """Returns a pixel of the test card that the screens show until their video plays: bars of color over a dark band, with a light disk in the middle."""
        if (x - 47.5) ** 2 + (y - 26.5) ** 2 <= 14**2:
            return (246, 231, 200)
        if y >= 42:
            return (33, 42, 82)
        bars = ((246, 231, 200), (255, 201, 60), (59, 184, 143), (77, 143, 232), (155, 111, 224), (240, 71, 62))
        return bars[x // 16]

    @staticmethod
    def test_card() -> bytes:
        return ModelFiles.picture(96, 54, ModelFiles.test_card_pixel).encode()

    @staticmethod
    def sun_letters() -> list[str]:
        """Returns the rows of a smiling sun on the sky, 32 by 32 letters of `WEBP_COLORS`."""
        rows = []
        for y in range(32):
            row = ""
            for x in range(32):
                dx, dy = x - 15.5, y - 15.5
                distance = math.sqrt(dx * dx + dy * dy)
                angle = math.atan2(dy, dx)
                letter = "s"
                if distance <= 9:
                    letter = "y"
                elif distance <= 13.5 and math.cos(angle * 8) > 0.55:
                    letter = "r"
                if (y in (12, 13)) and (x in (11, 12) or x in (19, 20)):
                    letter = "d"
                if y in (16, 17) and (x in (9, 10) or x in (21, 22)):
                    letter = "m"
                if 13 <= x <= 18 and y == 19 + (1 if 14 <= x <= 17 else 0):
                    letter = "d"
                if letter == "s" and (x * 7 + y * 3) % 23 == 0 and distance > 15:
                    letter = "w"
                row += letter
            rows.append(row)
        return rows

    @staticmethod
    def write_bits(bits: list, value: int, count: int) -> None:
        """Appends the lowest `count` bits of the value, the lowest first, as WebP packs its bits."""
        bits.extend((value >> index) & 1 for index in range(count))

    @staticmethod
    def webp(rows: list[str]) -> bytes:
        """Encodes the letters as a lossless WebP image without transforms, where the green, red, blue and alpha of each pixel take a simple prefix code of one or two symbols."""
        pixels = [ModelFiles.WEBP_COLORS[letter] for row in rows for letter in row]
        bits: list[int] = []
        ModelFiles.write_bits(bits, 0x2F, 8)
        ModelFiles.write_bits(bits, len(rows[0]) - 1, 14)
        ModelFiles.write_bits(bits, len(rows) - 1, 14)
        ModelFiles.write_bits(bits, 0, 4)
        # No transform, no color cache and no meta prefix codes.
        ModelFiles.write_bits(bits, 0, 3)
        channels = [sorted({pixel[1] for pixel in pixels}), sorted({pixel[0] for pixel in pixels}), sorted({pixel[2] for pixel in pixels}), [255], [0]]
        for symbols in channels:
            ModelFiles.write_bits(bits, 1, 1)
            ModelFiles.write_bits(bits, len(symbols) - 1, 1)
            ModelFiles.write_bits(bits, 1, 1)
            for symbol in symbols:
                ModelFiles.write_bits(bits, symbol, 8)
        for red, green, blue in pixels:
            for value, symbols in ((green, channels[0]), (red, channels[1]), (blue, channels[2])):
                if len(symbols) == 2:
                    ModelFiles.write_bits(bits, symbols.index(value), 1)
        bits.extend([0] * (-len(bits) % 8))
        data = bytes(sum(bits[start + index] << index for index in range(8)) for start in range(0, len(bits), 8))
        chunk = b"VP8L" + struct.pack("<I", len(data)) + data + (b"\0" if len(data) % 2 else b"")
        return b"RIFF" + struct.pack("<I", 4 + len(chunk)) + b"WEBP" + chunk

    @staticmethod
    def cottage(builder: GltfScene, roof_uri: str | None) -> None:
        """Builds the cottage on its patch of grass, with the roof texture in the buffer, or in the file that `roof_uri` names."""
        builder.document["asset"]["copyright"] = "Made for the tests of Haylen."
        image = builder.image(ModelFiles.roof_tiles(), "image/png") if roof_uri is None else builder.add("images", {"name": "Roof tiles", "uri": roof_uri})
        sampler = builder.add("samplers", {"magFilter": ModelFiles.LINEAR, "minFilter": ModelFiles.LINEAR_MIPMAP_LINEAR, "wrapS": ModelFiles.REPEAT, "wrapT": ModelFiles.REPEAT})
        tiles = builder.add("textures", {"name": "Roof tiles", "sampler": sampler, "source": image})
        grass = builder.material("Grass", "#7CC56B", 1.0)
        walls = builder.material("Walls", "#F6E7C8", 0.85)
        roof = builder.material("Roof", "#FFFFFF", 0.7, texture=tiles)
        wood = builder.material("Wood", "#8A5A3B", 0.8)
        glass = builder.material("Window", "#9ED8FF", 0.15, emissive="#3C5A70")
        stone = builder.material("Stone", "#9C8F88", 0.9)
        leaves = builder.material("Leaves", "#5CB85C", 0.9)

        trim = builder.material("Trim", "#FFF6E0", 0.7)
        beams = builder.material("Beams", "#6B4630", 0.8)
        brass = builder.material("Brass", "#D9A441", 0.35, 0.9)
        blossom = builder.material("Blossom", "#F07C9B", 0.8)

        door = ToyParts.door(0.36, 0.56, (0, 0, 0))
        panes = ToyParts.window(0.3, 0.3, (0, 0, 0))
        box = ToyParts.block((0.36, 0.09, 0.12), (0, -0.23, 0.07))
        flowers = ToyParts.lump([((-0.12 + 0.06 * index, -0.165 + 0.02 * (index % 2), 0.09), 0.036) for index in range(5)])
        parts = [
            (
                "Ground",
                [
                    (ToyParts.meadow(1.35), grass),
                    (MeshShape.merge(*[MeshShape.place(MeshShape.sphere(0.12, 8, 14), (0.04 * (-1) ** step, 0.1, 0.8 + 0.2 * step), (1.2, 0.16, 0.8)) for step in range(3)]), stone),
                ],
                (0, 0, 0),
            ),
            (
                "Walls",
                [
                    (MeshShape.place(MeshShape.box((1.6, 1.0, 1.3)), (0, 0.5, 0)), walls),
                    (ModelFiles.gables(), walls),
                    (ToyParts.block((1.68, 0.14, 1.38), (0, 0.07, 0), 0.03), stone),
                    (ModelFiles.beams(), beams),
                ],
                (0, 0.1, 0),
            ),
            ("Roof", [(ModelFiles.roof_slabs(1.9, 0.75, 1.6, 0.05), roof), (ToyParts.gable_trim(1.9, 0.75, 1.6, 0.0), beams)], (0, 1.1, 0)),
            ("Door", [(door["leaf"], wood), (door["frame"], trim), (door["knob"], brass), (ToyParts.block((0.56, 0.07, 0.24), (0, 0.0, 0.12), 0.02), stone)], (0, 0.13, 0.66)),
            *[(name, [(panes["glass"], glass), (panes["frame"], trim), (box, beams), (flowers, blossom)], (x, 0.77, 0.66)) for name, x in (("Window Left", -0.5), ("Window Right", 0.5))],
            ("Chimney", [(ToyParts.chimney((0, 0, 0), 0.52), stone)], (0.5, 1.3, -0.3)),
            ("Bush Left", [(ToyParts.lump([((0, 0, 0), 0.25), ((0.19, -0.06, 0.08), 0.18), ((-0.16, -0.07, 0.1), 0.17), ((0.03, 0.15, 0.04), 0.17)]), leaves)], (-0.95, 0.27, 0.62)),
            ("Bush Right", [(ToyParts.lump([((0, 0, 0), 0.18), ((-0.13, -0.04, 0.06), 0.13), ((0.12, -0.03, 0.08), 0.13)]), leaves)], (0.98, 0.22, 0.58)),
        ]
        children = [builder.node(name, mesh=builder.add_mesh(name, meshes), translation=list(place)) for name, meshes, place in parts]
        root = builder.node("Cottage")
        builder.adopt(root, children)
        builder.scene("Cottage", [root])

    @staticmethod
    def gables() -> dict:
        """Returns the two ends of the walls of a cottage from their top up to its roof."""
        mesh = MeshShape.empty()
        for x in (-0.8, 0.8):
            corners = [(x, 0.98, 0.65), (x, 0.98, -0.65), (x, 1.12, -0.65), (x, 1.72, 0.0), (x, 1.12, 0.65)]
            MeshShape.polygon(mesh, corners if x > 0 else corners[::-1])
        return mesh

    @staticmethod
    def roof_slabs(width: float, height: float, depth: float, thick: float) -> dict:
        """Returns the two sides of a roof as slabs of tiles that meet at the ridge, open toward the gables under them."""
        mesh = MeshShape.empty()
        x, z = width / 2, depth / 2
        for side in (1, -1):
            top = [(-side * x, 0, side * z), (side * x, 0, side * z), (side * x, height, 0), (-side * x, height, 0)]
            MeshShape.polygon(mesh, top, 0.5)
            MeshShape.polygon(mesh, [(point[0], point[1] - thick, point[2]) for point in reversed(top)], 0.5)
            MeshShape.polygon(mesh, [(-side * x, -thick, side * z), (side * x, -thick, side * z), top[1], top[0]], 0.5)
        return mesh

    @staticmethod
    def beams() -> dict:
        """Returns the timber of the walls of a cottage: a post at each corner, a rail around the top and a pair of braces on each side."""
        posts = [ToyParts.block((0.09, 0.98, 0.09), (x, 0.5, z), 0.015) for x in (-0.79, 0.79) for z in (-0.64, 0.64)]
        rails = [ToyParts.block((1.64, 0.08, 0.05), (0, 0.95, z), 0.012) for z in (-0.645, 0.645)] + [ToyParts.block((0.05, 0.08, 1.34), (x, 0.95, 0), 0.012) for x in (-0.795, 0.795)]
        braces = [ToyParts.rod((x, 0.2, side * 0.58), (x, 0.9, side * 0.12), 0.03, 8) for x in (-0.79, 0.79) for side in (-1, 1)]
        return MeshShape.merge(*posts, *rails, *braces)

    @staticmethod
    def cottage_files(files: dict) -> None:
        """Adds the cottage as one GLB file and as a `.gltf` file with its buffer and its roof texture in files beside it."""
        builder = GltfScene()
        ModelFiles.cottage(builder, None)
        files["cottage.glb"] = builder.glb()
        builder = GltfScene()
        ModelFiles.cottage(builder, "roof-tiles.png")
        text, binary = builder.separate("cottage.bin")
        files["cottage/cottage.gltf"] = text
        files["cottage/cottage.bin"] = binary
        files["cottage/roof-tiles.png"] = ModelFiles.roof_tiles()

    @staticmethod
    def materials_file(files: dict) -> None:
        """Adds a grid of 5 by 5 spheres on a stand, rough to the right of each row and more metal in each row further back, from a red plastic to gold."""
        builder = GltfScene()
        stand = builder.material("Stand", "#3B4152", 0.8)
        # Every sphere shares the accessors of the first, and only its material differs.
        shared = builder.primitive(MeshShape.sphere(0.3, 16, 24), stand)
        colors = ["#E0533F", "#E8743B", "#EE9A3A", "#F2B93F", "#F6CF56"]
        children = [builder.node("Stand", mesh=builder.add_mesh("Stand", [(MeshShape.box((4.2, 0.2, 4.2)), stand)]), translation=[0, 0.1, 0])]
        for row in range(5):
            metallic = row / 4
            for column in range(5):
                roughness = round(0.05 + column / 4 * 0.95, 4)
                name = f"Metal {metallic:.2f} rough {roughness:.2f}"
                material = builder.material(name, colors[row], roughness, metallic)
                mesh = builder.add("meshes", {"name": name, "primitives": [{**shared, "material": material}]})
                children.append(builder.node(name, mesh=mesh, translation=[(column - 2) * 0.8, 0.5, (2 - row) * 0.8]))
        root = builder.node("Materials")
        builder.adopt(root, children)
        builder.scene("Materials", [root])
        files["materials.glb"] = builder.glb()

    @staticmethod
    def textures_file(files: dict) -> None:
        """Adds five blocks in a row: the flower tile under the filter nearest, under the filter linear with mipmaps, repeated three times, mirrored three times, and a smiling sun of the extension `EXT_texture_webp` with a gray PNG fallback."""
        builder = GltfScene()
        builder.document["extensionsUsed"] = ["EXT_texture_webp"]
        flower = builder.image(ModelFiles.flower_tile(), "image/png")
        fallback = builder.image(ModelFiles.fallback_tile(), "image/png")
        sun = builder.image(ModelFiles.webp(ModelFiles.sun_letters()), "image/webp")
        nearest = builder.add("samplers", {"name": "Nearest", "magFilter": ModelFiles.NEAREST, "minFilter": ModelFiles.NEAREST, "wrapS": ModelFiles.CLAMP, "wrapT": ModelFiles.CLAMP})
        smooth = builder.add("samplers", {"name": "Linear", "magFilter": ModelFiles.LINEAR, "minFilter": ModelFiles.LINEAR_MIPMAP_LINEAR, "wrapS": ModelFiles.CLAMP, "wrapT": ModelFiles.CLAMP})
        repeat = builder.add("samplers", {"name": "Repeat", "magFilter": ModelFiles.NEAREST, "minFilter": ModelFiles.NEAREST, "wrapS": ModelFiles.REPEAT, "wrapT": ModelFiles.REPEAT})
        mirror = builder.add("samplers", {"name": "Mirror", "magFilter": ModelFiles.NEAREST, "minFilter": ModelFiles.NEAREST, "wrapS": ModelFiles.MIRROR, "wrapT": ModelFiles.MIRROR})
        blocks = [
            ("Nearest", {"sampler": nearest, "source": flower}, 1.0),
            ("Linear", {"sampler": smooth, "source": flower}, 1.0),
            ("Repeat", {"sampler": repeat, "source": flower}, 3.0),
            ("Mirror", {"sampler": mirror, "source": flower}, 3.0),
            ("WebP", {"sampler": smooth, "source": fallback, "extensions": {"EXT_texture_webp": {"source": sun}}}, 1.0),
        ]
        plinth = builder.material("Plinth", "#3B4152", 0.8)
        children = []
        for index, (name, texture, tile) in enumerate(blocks):
            texture_index = builder.add("textures", {"name": name, **texture})
            material = builder.material(name, "#FFFFFF", 0.7, texture=texture_index)
            parts = [(MeshShape.place(MeshShape.box((0.8, 0.8, 0.8), tile), (0, 0.6, 0)), material), (MeshShape.place(MeshShape.box((0.9, 0.2, 0.9)), (0, 0.1, 0)), plinth)]
            children.append(builder.node(name, mesh=builder.add_mesh(name, parts), translation=[(index - 2) * 1.15, 0, 0]))
        root = builder.node("Textures")
        builder.adopt(root, children)
        builder.scene("Textures", [root])
        files["textures.glb"] = builder.glb()

    @staticmethod
    def tree(builder: GltfScene, name: str, place: tuple, height: float, bark: int, leaves: int) -> int:
        trunk = ToyParts.lathe([(0.0, 0.0), (0.13, 0.0), (0.08, 0.12), (0.07, height * 0.3), (0.0, height * 0.3)], 12)
        mesh = builder.add_mesh(name, [(trunk, bark), (ToyParts.pine(height), leaves)])
        return builder.node(name, mesh=mesh, translation=list(place))

    @staticmethod
    def tent() -> dict:
        """Returns a ridge tent 1.4 meters wide along `x`, 1 meter high and open at the end that looks along `x`: the canvas in two layers with the flaps rolled aside, the poles, the pegs with their ropes and the mat inside."""
        slope, length = math.atan2(1.0, 0.65), math.hypot(1.0, 0.65)
        canvas, wood = [], []
        for side in (-1, 1):
            sheet = ToyParts.pitch(MeshShape.rounded_box((1.4, 0.035, length + 0.06), 0.015, 2), side * slope)
            canvas.append(MeshShape.place(sheet, (0, 0.5, side * 0.325)))
            canvas.append(ToyParts.rod((0.71, 0.02, side * 0.6), (0.71, 0.93, side * 0.05), 0.05, 10))
            wood.append(ToyParts.rod((-0.72, 0.0, side * 0.68), (-0.72, 1.06, side * -0.03), 0.022, 8))
            wood.append(ToyParts.rod((0.76, 0.0, side * 0.7), (0.76, 1.1, side * -0.05), 0.022, 8))
            for x in (-0.6, 0.6):
                wood.append(ToyParts.rod((x, 0.12, side * 0.62), (x, 0.0, side * 0.92), 0.008, 6))
                wood.append(ToyParts.rod((x, 0.0, side * 0.92), (x, 0.08, side * 0.97), 0.018, 6))
        back = MeshShape.empty()
        MeshShape.polygon(back, [(-0.66, 0.0, -0.64), (-0.66, 0.0, 0.64), (-0.66, 0.98, 0.0)])
        MeshShape.polygon(back, [(-0.65, 0.0, 0.64), (-0.65, 0.0, -0.64), (-0.65, 0.98, 0.0)])
        wood.append(ToyParts.rod((-0.8, 1.02, 0), (0.84, 1.02, 0), 0.024, 8))
        return {
            "canvas": MeshShape.merge(*canvas, back),
            "wood": MeshShape.merge(*wood),
            "mat": ToyParts.block((1.25, 0.07, 0.95), (0.02, 0.035, 0), 0.03),
            "pillow": ToyParts.block((0.24, 0.1, 0.5), (-0.42, 0.11, 0), 0.045),
        }

    @staticmethod
    def campsite_file(files: dict) -> None:
        """Adds a campsite at dusk with a tent, a campfire, trees and a lantern, three cameras of both projections and the lights of the extension `KHR_lights_punctual`: the fire, the lantern and the moon."""
        builder = GltfScene()
        builder.document["extensionsUsed"] = ["KHR_lights_punctual"]
        builder.document["extensions"] = {
            "KHR_lights_punctual": {
                "lights": [
                    {"name": "Fire", "type": "point", "color": Srgb.linear_factors("#FF9A48"), "intensity": 14, "range": 5},
                    {"name": "Lantern", "type": "spot", "color": Srgb.linear_factors("#FFE7A8"), "intensity": 40, "range": 7, "spot": {"innerConeAngle": 0.25, "outerConeAngle": 0.5}},
                    {"name": "Moon", "type": "directional", "color": Srgb.linear_factors("#9DB4FF"), "intensity": 0.8},
                ]
            }
        }
        grass = builder.material("Grass", "#5E9E57", 1.0)
        canvas = builder.material("Tent", "#F0874A", 0.85)
        wood = builder.material("Wood", "#7A4E33", 0.9)
        stone = builder.material("Stone", "#9A9AA2", 0.9)
        flame = builder.material("Flame", "#FFB347", 0.9, emissive="#FF8A2E", strength=6)
        glow = builder.material("Lamp", "#FFE7A8", 0.5, emissive="#FFE7A8", strength=4)
        leaves = builder.material("Pine", "#3F8F58", 0.9)
        metal = builder.material("Metal", "#4A4E5A", 0.4, 1.0)

        mat = builder.material("Blanket", "#3E7CB1", 0.95)
        linen = builder.material("Pillow", "#FFF6E0", 0.95)
        embers = builder.material("Embers", "#5A2A1E", 0.9, emissive="#FF5A1E", strength=2)

        stones = [
            MeshShape.place(MeshShape.sphere(0.1, 8, 12), (0.36 * math.cos(angle), 0.04, 0.36 * math.sin(angle)), (1, 0.7, 0.85), yaw=angle) for angle in (index * math.tau / 9 for index in range(9))
        ]
        logs = [
            ToyParts.rod((0.24 * math.cos(angle), 0.03, 0.24 * math.sin(angle)), (-0.05 * math.cos(angle), 0.32, -0.05 * math.sin(angle)), 0.036, 9)
            for angle in (index * math.tau / 5 + 0.3 for index in range(5))
        ]
        tongue = [(0.0, 0.0), (0.07, 0.02), (0.1, 0.09), (0.085, 0.18), (0.045, 0.29), (0.0, 0.42)]
        flames = [
            MeshShape.place(ToyParts.lathe(tongue, 12), place, (size, tall, size))
            for place, size, tall in (((0, 0.08, 0), 1.25, 1.1), ((0.09, 0.07, 0.05), 0.75, 0.72), ((-0.08, 0.07, 0.06), 0.7, 0.6), ((0.01, 0.07, -0.1), 0.75, 0.66))
        ]
        ash = MeshShape.place(MeshShape.sphere(0.28, 8, 16), (0, 0.0, 0), (1, 0.16, 1))
        fire_mesh = builder.add_mesh("Campfire", [(MeshShape.merge(*stones), stone), (MeshShape.merge(*logs), wood), (ash, embers), (MeshShape.merge(*flames), flame)])
        crook = MeshShape.merge(
            ToyParts.lathe([(0.0, 0.0), (0.09, 0.0), (0.08, 0.04), (0.035, 0.08), (0.03, 1.86), (0.0, 1.9)], 12),
            ToyParts.rod((0, 1.8, 0), (-0.24, 1.86, 0), 0.02, 8),
            ToyParts.rod((-0.22, 1.86, 0), (-0.22, 1.74, 0), 0.008, 6),
            MeshShape.place(ToyParts.lathe([(0.0, 0.0), (0.1, 0.0), (0.1, 0.02), (0.03, 0.08), (0.0, 0.09)], 14), (-0.22, 1.68, 0)),
            MeshShape.place(ToyParts.lathe([(0.0, 0.0), (0.085, 0.0), (0.085, 0.03), (0.0, 0.03)], 14), (-0.22, 1.46, 0)),
            *[
                ToyParts.rod((-0.22 + 0.075 * math.cos(turn), 1.48, 0.075 * math.sin(turn)), (-0.22 + 0.075 * math.cos(turn), 1.69, 0.075 * math.sin(turn)), 0.007, 6)
                for turn in (index * math.pi / 2 for index in range(4))
            ],
        )
        lantern_mesh = builder.add_mesh(
            "Lantern", [(crook, metal), (MeshShape.place(ToyParts.lathe([(0.0, 0.0), (0.055, 0.0), (0.065, 0.09), (0.055, 0.18), (0.0, 0.18)], 14), (-0.22, 1.49, 0)), glow)]
        )
        tent = ModelFiles.tent()
        tent_mesh = builder.add_mesh("Tent", [(tent["canvas"], canvas), (tent["wood"], wood), (tent["mat"], mat), (tent["pillow"], linen)])
        seat = ToyParts.rod((1.05, 0.13, 1.35), (0.15, 0.13, 1.55), 0.13, 14)
        children = [
            builder.node("Ground", mesh=builder.add_mesh("Ground", [(ToyParts.meadow(2.8), grass), (MeshShape.place(seat, (0, 0.1, 0)), wood)]), translation=[0, -0.1, 0]),
            builder.node("Tent", mesh=tent_mesh, translation=[-0.9, 0, -0.5], rotation=VectorMath.axis_angle((0, 1, 0), -0.6)),
            builder.node("Campfire", mesh=fire_mesh, translation=[0.5, 0, 0.5]),
            builder.node("Lantern", mesh=lantern_mesh, translation=[1.5, 0, -0.9]),
            ModelFiles.tree(builder, "Pine Left", (-2.0, 0, 0.7), 2.2, wood, leaves),
            ModelFiles.tree(builder, "Pine Back", (0.3, 0, -1.9), 2.6, wood, leaves),
            ModelFiles.tree(builder, "Pine Right", (2.0, 0, 0.9), 1.8, wood, leaves),
        ]
        fire_light = builder.node("Fire Light", translation=[0.5, 0.45, 0.5], extensions={"KHR_lights_punctual": {"light": 0}})
        lantern_light = builder.node(
            "Lantern Light", translation=[1.28, 1.44, -0.9], rotation=VectorMath.look_rotation((1.28, 1.44, -0.9), (-0.6, 0, -0.3)), extensions={"KHR_lights_punctual": {"light": 1}}
        )
        moon = builder.node("Moon", rotation=VectorMath.look_rotation((2, 4, 3), (0, 0, 0)), extensions={"KHR_lights_punctual": {"light": 2}})
        builder.add("cameras", {"name": "Overview", "type": "perspective", "perspective": {"yfov": 0.85, "znear": 0.1, "zfar": 60, "aspectRatio": 1.78}})
        builder.add("cameras", {"name": "By the fire", "type": "perspective", "perspective": {"yfov": 0.6, "znear": 0.05}})
        builder.add("cameras", {"name": "Map", "type": "orthographic", "orthographic": {"xmag": 3.2, "ymag": 3.2, "znear": 0.1, "zfar": 20}})
        overview = builder.node("Overview Camera", camera=0, translation=[4.2, 3.0, 4.6], rotation=VectorMath.look_rotation((4.2, 3.0, 4.6), (0, 0.4, 0)))
        close = builder.node("Fire Camera", camera=1, translation=[1.4, 0.7, 1.9], rotation=VectorMath.look_rotation((1.4, 0.7, 1.9), (-0.4, 0.4, -0.3)))
        top = builder.node("Map Camera", camera=2, translation=[0, 8, 0], rotation=VectorMath.look_rotation((0, 8, 0), (0, 0, 0), (0, 0, -1)))
        root = builder.node("Campsite")
        builder.adopt(root, [*children, fire_light, lantern_light, moon, overview, close, top])
        builder.scene("Campsite", [root])
        files["campsite.glb"] = builder.glb()

    @staticmethod
    def crane_file(files: dict) -> None:
        """Adds a crane whose parts hang from each other: the base, the turret that turns on it, the boom that rises from the turret, the arm at the end of the boom and the hook at the end of the arm, each node placed at the joint it turns around."""
        builder = GltfScene()
        paint = builder.material("Crane", "#F2B93F", 0.55)
        dark = builder.material("Steel", "#3B4152", 0.5, 0.6)
        cab = builder.material("Cab", "#E0533F", 0.5)
        window = builder.material("Cab Window", "#9ED8FF", 0.1)
        hook = builder.material("Hook", "#E0533F", 0.35, 0.8)
        rubber = builder.material("Tracks", "#23263A", 0.85)
        cream = builder.material("Stripes", "#F6E7C8", 0.6)

        tracks, wheels = [], []
        for side in (-1, 1):
            tracks.append(ToyParts.block((1.5, 0.26, 0.3), (0, 0.14, side * 0.55), 0.12))
            tracks.extend(ToyParts.block((0.06, 0.03, 0.32), (-0.6 + 0.12 * index, 0.275, side * 0.55), 0.01) for index in range(11))
            wheels.extend(ToyParts.rod((x, 0.14, side * 0.68), (x, 0.14, side * 0.72), 0.08, 18) for x in (-0.55, -0.18, 0.18, 0.55))
        chassis = MeshShape.merge(ToyParts.block((1.0, 0.14, 0.86), (0, 0.2, 0), 0.04), MeshShape.place(MeshShape.cylinder(0.42, 0.06, 28), (0, 0.25, 0)))
        base = builder.add_mesh("Base", [(MeshShape.merge(*tracks), rubber), (chassis, dark), (MeshShape.merge(*wheels), paint)])

        deck = MeshShape.merge(ToyParts.lathe([(0.0, 0.0), (0.44, 0.0), (0.46, 0.04), (0.46, 0.08), (0.0, 0.08)], 28), ToyParts.block((1.1, 0.14, 0.66), (-0.12, 0.14, 0), 0.04))
        house = MeshShape.merge(ToyParts.block((0.42, 0.36, 0.6), (-0.38, 0.37, 0), 0.05), ToyParts.block((0.44, 0.5, 0.26), (0.14, 0.45, 0.2), 0.05))
        weight = ToyParts.block((0.2, 0.34, 0.7), (-0.68, 0.32, 0), 0.05)
        panes = [
            ToyParts.block((0.02, 0.26, 0.19), (0.362, 0.5, 0.2), 0.008),
            ToyParts.block((0.27, 0.24, 0.02), (0.15, 0.51, 0.332), 0.008),
            ToyParts.block((0.27, 0.24, 0.02), (0.15, 0.51, 0.068), 0.008),
        ]
        grille = [ToyParts.block((0.2, 0.02, 0.02), (-0.38, 0.32 + 0.045 * index, 0.305), 0.006) for index in range(4)]
        mast = [ToyParts.rod((-0.3, 0.52, side * 0.12), (-0.12, 1.08, side * 0.04), 0.024, 8) for side in (-1, 1)]
        exhaust = ToyParts.rod((-0.48, 0.5, -0.2), (-0.48, 0.74, -0.2), 0.03, 10)
        turret = builder.add_mesh("Turret", [(deck, paint), (house, cab), (MeshShape.merge(*panes), window), (MeshShape.merge(weight, *grille, *mast, exhaust), dark)])

        joint = [ToyParts.rod((0, 0, -0.15), (0, 0, 0.15), 0.075, 18)]
        boom = builder.add_mesh("Boom", [(ToyParts.lattice(1.8, 0.24, 0.22, 7, 0.72), paint), (MeshShape.merge(*joint), dark)])
        knee = ToyParts.rod((0, 0, -0.115), (0, 0, 0.115), 0.065, 18)
        tip = ToyParts.rod((1.1, 0, -0.065), (1.1, 0, 0.065), 0.055, 18)
        arm = builder.add_mesh("Arm", [(ToyParts.lattice(1.1, 0.17, 0.158, 5, 0.6), paint), (MeshShape.merge(knee, tip), dark)])

        cable = ToyParts.rod((0, 0, 0), (0, -0.46, 0), 0.01, 8)
        pulley = ToyParts.block((0.13, 0.17, 0.1), (0, -0.52, 0), 0.03)
        bend = [(0, -0.6, 0), (0, -0.66, 0), (0.035, -0.715, 0), (0.03, -0.785, 0), (-0.03, -0.815, 0), (-0.085, -0.785, 0), (-0.1, -0.725, 0)]
        claw = MeshShape.merge(
            *[ToyParts.rod(first, second, 0.026 - 0.002 * index, 10) for index, (first, second) in enumerate(itertools.pairwise(bend))],
            *[MeshShape.place(MeshShape.sphere(0.026 - 0.002 * index, 8, 10), point) for index, point in enumerate(bend)],
        )
        hook_mesh = builder.add_mesh("Hook", [(cable, dark), (pulley, cream), (claw, hook)])
        hook_node = builder.node("Hook", mesh=hook_mesh, translation=[1.1, 0, 0])
        arm_node = builder.node("Arm", mesh=arm, translation=[1.8, 0, 0], rotation=VectorMath.axis_angle((0, 0, 1), -0.6), children=[hook_node])
        boom_node = builder.node("Boom", mesh=boom, translation=[0.15, 0.6, 0], rotation=VectorMath.axis_angle((0, 0, 1), 0.5), children=[arm_node])
        turret_node = builder.node("Turret", mesh=turret, translation=[0, 0.3, 0], children=[boom_node])
        base_node = builder.node("Base", mesh=base, children=[turret_node])
        builder.scene("Crane", [base_node])
        files["crane.glb"] = builder.glb()

    @staticmethod
    def animation(builder: GltfScene, name: str, channels: list) -> None:
        """Adds an animation of channels, each the node, the path, the interpolation, the times and the values."""
        samplers, targets = [], []
        for node, path, interpolation, times, values in channels:
            kind = "VEC4" if path == "rotation" else "VEC3"
            sampler = {"input": builder.accessor(times, "float", "SCALAR"), "output": builder.accessor(values, "float", kind, bounds=False), "interpolation": interpolation}
            targets.append({"sampler": len(samplers), "target": {"node": node, "path": path}})
            samplers.append(sampler)
        builder.add("animations", {"name": name, "samplers": samplers, "channels": targets})

    @staticmethod
    def windmill_file(files: dict) -> None:
        """Adds a windmill and a sheep with four animations of the three interpolations of glTF: the sails spin with linear keys, the cap sways with linear keys, the sheep hops along a cubic spline and squashes as it lands, and the flag flips with step keys."""
        builder = GltfScene()
        grass = builder.material("Grass", "#7CC56B", 1.0)
        walls = builder.material("Walls", "#F6E7C8", 0.85)
        roof = builder.material("Cap", "#8A5A3B", 0.75)
        sail = builder.material("Sails", "#FFFFFF", 0.8)
        wood = builder.material("Wood", "#6B4630", 0.8)
        flag = builder.material("Flag", "#E0533F", 0.7)
        wool = builder.material("Wool", "#FAF7F0", 1.0)
        face = builder.material("Face", "#3B3340", 0.7)

        stone = builder.material("Stone", "#9C8F88", 0.9)
        glass = builder.material("Window", "#9ED8FF", 0.15, emissive="#3C5A70")
        eye = builder.material("Eyes", "#FFFFFF", 0.4)

        path = [MeshShape.place(MeshShape.sphere(0.15, 8, 14), (0.1 * math.sin(step * 1.7), 0.1, 1.05 + 0.3 * step), (1.2, 0.14, 0.8)) for step in range(5)]
        bushes = ToyParts.lump([((-1.7, 0.22, -0.5), 0.26), ((-1.5, 0.18, -0.36), 0.18), ((-1.88, 0.17, -0.34), 0.17), ((1.5, 0.2, -1.0), 0.24), ((1.68, 0.17, -0.86), 0.17)])
        leaves = builder.material("Leaves", "#5CB85C", 0.9)
        ground = builder.node("Ground", mesh=builder.add_mesh("Ground", [(ToyParts.meadow(2.6), grass), (MeshShape.merge(*path), stone), (bushes, leaves)]), translation=[0, -0.1, 0])

        shaft = ToyParts.lathe([(0.0, 0.16), (0.72, 0.16), (0.65, 0.7), (0.55, 1.4), (0.52, 2.0), (0.0, 2.0)], 28)
        footing = ToyParts.lathe([(0.0, 0.0), (0.84, 0.0), (0.84, 0.1), (0.8, 0.18), (0.0, 0.18)], 28)
        bands = MeshShape.merge(
            *[
                MeshShape.place(ToyParts.lathe([(radius - 0.03, 0.0), (radius + 0.03, 0.01), (radius + 0.03, 0.07), (radius - 0.03, 0.08)], 28), (0, height, 0))
                for radius, height in ((0.605, 1.02), (0.52, 1.9))
            ]
        )
        door = ToyParts.door(0.36, 0.58, (0, 0.18, 0.7))
        panes = [ToyParts.window(0.2, 0.24, (0, 1.42, 0.555))]
        side = [{name: MeshShape.place(mesh, yaw=turn) for name, mesh in ToyParts.window(0.18, 0.22, (0, 0.78, 0.65)).items()} for turn in (math.pi / 2, -math.pi / 2)]
        frames = MeshShape.merge(door["frame"], bands, *[pane["frame"] for pane in (*panes, *side)])
        tower = builder.add_mesh(
            "Tower",
            [
                (shaft, walls),
                (MeshShape.merge(footing, ToyParts.block((0.5, 0.12, 0.3), (0, 0.06, 0.92))), stone),
                (MeshShape.merge(door["leaf"], frames), wood),
                (MeshShape.merge(*[pane["glass"] for pane in (*panes, *side)]), glass),
            ],
        )

        dome = ToyParts.lathe([(0.0, -0.02), (0.64, -0.02), (0.66, 0.03), (0.6, 0.12), (0.6, 0.12), (0.54, 0.34), (0.38, 0.58), (0.16, 0.73), (0.0, 0.76)], 28)
        axle = ToyParts.rod((0, 0.25, 0.3), (0, 0.25, 0.72), 0.06, 14)
        cap = builder.add_mesh("Cap", [(dome, roof), (axle, wood)])

        blades, cloth = [], []
        for quarter in range(4):
            turn = quarter * math.pi / 2
            spars = [ToyParts.rod((0, 0.05, 0.02), (0, 1.32, 0.02), 0.028, 8), ToyParts.rod((0.24, 0.32, 0.02), (0.24, 1.3, 0.02), 0.014, 6)]
            rungs = [ToyParts.rod((-0.02, 0.34 + 0.16 * rung, 0.03), (0.25, 0.34 + 0.16 * rung, 0.03), 0.011, 6) for rung in range(7)]
            blades.extend(MeshShape.roll(bar, turn) for bar in (*spars, *rungs))
            cloth.append(MeshShape.roll(ToyParts.block((0.21, 0.94, 0.016), (0.125, 0.82, 0.008), 0.006), turn))
        nose = MeshShape.merge(ToyParts.pitch(ToyParts.lathe([(0.0, -0.06), (0.11, -0.06), (0.12, 0.0), (0.09, 0.07), (0.0, 0.12)], 16), math.pi / 2), *blades)
        hub = builder.add_mesh("Sails", [(MeshShape.merge(*cloth), sail), (nose, wood)])
        pennant = MeshShape.merge(*[ToyParts.block((0.09, 0.2 - 0.045 * index, 0.02), (0.055 + 0.075 * index, 0.39, 0.012 * (-1) ** index), 0.008) for index in range(4)])
        pole = builder.add_mesh("Flag", [(MeshShape.merge(MeshShape.cylinder(0.018, 0.5, 8), MeshShape.place(MeshShape.sphere(0.034, 8, 10), (0, 0.51, 0))), wood), (pennant, flag)])

        fleece = [((0.0, 0.44, 0.0), 0.27), ((0.2, 0.47, 0.0), 0.22), ((-0.21, 0.46, 0.0), 0.22), ((-0.36, 0.5, 0.0), 0.08), ((0.4, 0.68, 0.0), 0.11)]
        fleece.extend(((0.17 * math.cos(turn) * 1.3, 0.47 + 0.13 * math.sin(turn * 2 + 0.6), 0.2 * math.sin(turn)), 0.14) for turn in (index * math.tau / 8 for index in range(8)))
        legs = [MeshShape.place(ToyParts.lathe([(0.0, 0.0), (0.05, 0.0), (0.05, 0.04), (0.036, 0.09), (0.036, 0.26), (0.0, 0.26)], 10), (x, 0.0, z)) for x in (-0.17, 0.18) for z in (-0.12, 0.12)]
        muzzle = MeshShape.merge(
            MeshShape.place(MeshShape.sphere(0.13, 10, 16), (0.45, 0.58, 0), (1.15, 0.95, 0.85)),
            *[MeshShape.place(MeshShape.sphere(0.055, 8, 12), (0.4, 0.62, sign * 0.15), (0.6, 0.55, 1.3)) for sign in (-1, 1)],
        )
        eyes = ToyParts.lump([((0.54, 0.62, sign * 0.075), 0.026) for sign in (-1, 1)])
        sheep_mesh = builder.add_mesh("Sheep", [(ToyParts.lump(fleece), wool), (MeshShape.merge(muzzle, *legs), face), (eyes, eye)])

        hub_node = builder.node("Sails", mesh=hub, translation=[0, 0.25, 0.72])
        flag_node = builder.node("Flag", mesh=pole, translation=[0, 0.75, 0])
        cap_node = builder.node("Cap", mesh=cap, translation=[0, 2.0, 0], children=[hub_node, flag_node])
        tower_node = builder.node("Tower", mesh=tower, children=[cap_node])
        sheep_node = builder.node("Sheep", mesh=sheep_mesh, translation=[1.5, 0, 0.9], rotation=VectorMath.axis_angle((0, 1, 0), -0.6))
        root = builder.node("Windmill")
        builder.adopt(root, [ground, tower_node, sheep_node])
        builder.scene("Windmill", [root])

        spin = [VectorMath.axis_angle((0, 0, 1), -step * math.pi / 2) for step in range(5)]
        ModelFiles.animation(builder, "Spin", [(hub_node, "rotation", "LINEAR", [0.0, 1.0, 2.0, 3.0, 4.0], spin)])
        sway = [VectorMath.axis_angle((0, 1, 0), angle) for angle in (0.0, 0.5, 0.0, -0.5, 0.0)]
        ModelFiles.animation(builder, "Sway", [(cap_node, "rotation", "LINEAR", [0.0, 1.5, 3.0, 4.5, 6.0], sway)])
        start, top, end = (1.5, 0.0, 0.9), (0.9, 0.7, 1.3), (0.3, 0.0, 1.7)
        # Each key of a cubic spline holds the tangent that reaches it, its value and the tangent that leaves it, so the sheep leaves the ground fast, rests a moment at the top and lands fast.
        hop_values = [(0.0, 0.0, 0.0), start, (-1.2, 2.8, 0.8), (-1.2, 0.0, 0.8), top, (-1.2, 0.0, 0.8), (-1.2, -2.8, 0.8), end, (0.0, 0.0, 0.0)]
        squash = [(1.0, 1.0, 1.0), (1.0, 1.0, 1.0), (1.15, 0.75, 1.15), (1.0, 1.0, 1.0)]
        ModelFiles.animation(builder, "Hop", [(sheep_node, "translation", "CUBICSPLINE", [0.0, 0.5, 1.0], hop_values), (sheep_node, "scale", "LINEAR", [0.0, 0.85, 1.0, 1.2], squash)])
        flip = [VectorMath.axis_angle((0, 1, 0), angle) for angle in (0.0, math.pi / 2, math.pi, math.pi * 1.5)]
        ModelFiles.animation(builder, "Flag", [(flag_node, "rotation", "STEP", [0.0, 0.5, 1.0, 1.5], flip)])
        files["windmill.glb"] = builder.glb()

    @staticmethod
    def behavior_value(kind: str, *values: object) -> dict:
        """Returns a value of a behavior graph, or only its type when it has no first value."""
        value: dict = {"type": ModelFiles.BEHAVIOR_TYPES.index(kind)}
        if values:
            value["value"] = list(values)
        return value

    @staticmethod
    def behavior_node(graph: dict, operation: str, configuration: dict | None = None, **values: object) -> int:
        """Adds a node of an operation to a behavior graph and returns its index. Each value is the index of the node whose result `value` it reads, a pair of a node and the name of its result, or a value of `behavior_value`."""
        declaration: dict = {"op": operation}
        if operation in ModelFiles.BEHAVIOR_EXTENSIONS:
            declaration["extension"] = ModelFiles.BEHAVIOR_EXTENSIONS[operation]
        for sockets, kinds in (("inputValueSockets", ModelFiles.BEHAVIOR_INPUTS), ("outputValueSockets", ModelFiles.BEHAVIOR_OUTPUTS)):
            if operation in kinds:
                declaration[sockets] = {name: ModelFiles.behavior_value(kind) for name, kind in kinds[operation].items()}
        if declaration not in graph["declarations"]:
            graph["declarations"].append(declaration)
        node: dict = {"declaration": graph["declarations"].index(declaration)}
        if configuration:
            node["configuration"] = {name: {"value": value if isinstance(value, list) else [value]} for name, value in configuration.items()}
        for name, value in values.items():
            source = {"node": value} if isinstance(value, int) else {"node": value[0], "socket": value[1]} if isinstance(value, tuple) else value
            node.setdefault("values", {})[name] = source
        graph["nodes"].append(node)
        return len(graph["nodes"]) - 1

    @staticmethod
    def behavior_flow(graph: dict, *steps: int, socket: str = "out") -> None:
        """Runs the nodes of the steps one after another, the first link from the flow `socket` of the first node."""
        for source, target in itertools.pairwise(steps):
            graph["nodes"][source].setdefault("flows", {})[socket] = {"node": target}
            socket = "out"

    @staticmethod
    def signal_graph(door: int, lamp: int, vane: int, paint: int, glow: int) -> dict:
        """Returns the behavior graph of the signal cottage. A press on the door swings it on its hinge and reports it once it stops, a press on the lamp or the event `lamp:set` lights it, a pointer over the door brightens its paint, a door that stopped rings the bell that the app adds, and the vane turns at the speed of the variable `wind`."""
        value, node = ModelFiles.behavior_value, ModelFiles.behavior_node
        graph: dict = {
            "name": "signals",
            "types": [{"signature": kind} for kind in ModelFiles.BEHAVIOR_TYPES],
            "variables": [
                {"name": "open", **value("bool", False)},
                {"name": "lit", **value("bool", False)},
                {"name": "wind", **value("float", 0.8)},
                {"name": "angle", **value("float", 0)},
            ],
            "events": [
                {"id": "lamp:set", "values": {"on": value("bool", False)}},
                {"id": "lamp:changed", "values": {"lit": value("bool")}},
                {"id": "door:moved", "values": {"open": value("bool")}},
                {"id": "door:hover", "values": {"over": value("bool")}},
            ],
            "declarations": [],
            "nodes": [],
        }
        is_open, is_lit, wind, angle = range(4)
        lamp_set, lamp_changed, door_moved, door_hover = range(4)
        kind = ModelFiles.BEHAVIOR_TYPES.index

        # The door turns to the other side of its hinge from wherever it stands, so a press while it still swings turns it back.
        press = node(graph, "event/onSelect", {"nodeIndex": door})
        opened = node(graph, "variable/get", {"variable": is_open})
        store = node(graph, "variable/set", {"variables": [is_open]}, **{str(is_open): node(graph, "math/not", a=opened)})
        hinge = node(graph, "math/select", condition=opened, a=value("float4", *VectorMath.axis_angle((0, 1, 0), -1.9)), b=value("float4", 0, 0, 0, 1))
        eased = {"p1": value("float2", 0.35, 0), "p2": value("float2", 0.25, 1)}
        swing = node(graph, "pointer/interpolate", {"pointer": f"/nodes/{door}/rotation", "type": kind("float4")}, value=hinge, duration=value("float", 0.7), **eased)
        report = node(graph, "event/send", {"event": door_moved}, open=opened)
        ModelFiles.behavior_flow(graph, press, store, swing)
        bell = node(graph, "bell/ring", open=opened)
        ModelFiles.behavior_flow(graph, swing, report, bell, socket="done")

        # The press turns the lamp over and the event of the app sets it, and both go on to the glow of the glass and the light around it.
        touch = node(graph, "event/onSelect", {"nodeIndex": lamp})
        order = node(graph, "event/receive", {"event": lamp_set})
        lit = node(graph, "variable/get", {"variable": is_lit})
        flip = node(graph, "variable/set", {"variables": [is_lit]}, **{str(is_lit): node(graph, "math/not", a=lit)})
        obey = node(graph, "variable/set", {"variables": [is_lit]}, **{str(is_lit): (order, "on")})
        strength = node(graph, "math/select", condition=lit, a=value("float", 6), b=value("float", 0))
        shine = node(graph, "pointer/set", {"pointer": f"/materials/{glow}/extensions/KHR_materials_emissive_strength/emissiveStrength", "type": kind("float")}, value=strength)
        power = node(graph, "math/select", condition=lit, a=value("float", 9), b=value("float", 0))
        light = node(graph, "pointer/set", {"pointer": "/extensions/KHR_lights_punctual/lights/0/intensity", "type": kind("float")}, value=power)
        tell = node(graph, "event/send", {"event": lamp_changed}, lit=lit)
        ModelFiles.behavior_flow(graph, touch, flip, shine, light, tell)
        ModelFiles.behavior_flow(graph, order, obey, shine)

        for operation, over, color in (("event/onHoverIn", True, "#F7A145"), ("event/onHoverOut", False, "#C7502F")):
            pointer = node(graph, operation, {"nodeIndex": door})
            tint = node(
                graph,
                "pointer/set",
                {"pointer": f"/materials/{paint}/pbrMetallicRoughness/baseColorFactor", "type": kind("float4")},
                value=value("float4", *Srgb.linear_factors(color), 1),
            )
            note = node(graph, "event/send", {"event": door_hover}, over=value("bool", over))
            ModelFiles.behavior_flow(graph, pointer, tint, note)

        # The first tick has no tick before it and gives no number, so it adds no time.
        tick = node(graph, "event/onTick")
        first = node(graph, "math/isNaN", a=(tick, "timeSinceLastTick"))
        passed = node(graph, "math/select", condition=first, a=value("float", 0), b=(tick, "timeSinceLastTick"))
        step = node(graph, "math/mul", a=node(graph, "variable/get", {"variable": wind}), b=passed)
        turned = node(graph, "variable/get", {"variable": angle})
        keep = node(graph, "variable/set", {"variables": [angle]}, **{str(angle): node(graph, "math/add", a=turned, b=step)})
        around = node(graph, "math/quatFromAxisAngle", axis=value("float3", 0, 1, 0), angle=turned)
        spin = node(graph, "pointer/set", {"pointer": f"/nodes/{vane}/rotation", "type": kind("float4")}, value=around)
        ModelFiles.behavior_flow(graph, tick, keep, spin)
        return graph

    @staticmethod
    def signal_cottage_file(files: dict) -> None:
        """Adds the signal cottage, whose door hangs on its hinge in front of a warm room, with a lamp on a post beside it and a weather vane on its roof, which the behavior graph of the file moves and lights."""
        builder = GltfScene()
        builder.document["extensionsUsed"] = ["KHR_interactivity", "KHR_lights_punctual", "KHR_node_hoverability", "KHR_node_selectability", "SAMPLE_bell"]
        grass = builder.material("Grass", "#7CC56B", 1.0)
        walls = builder.material("Walls", "#F6E7C8", 0.85)
        roof = builder.material("Roof", "#4F7FA8", 0.7)
        paint = builder.material("Door Paint", "#C7502F", 0.6)
        room = builder.material("Room", "#FFC873", 0.9, emissive="#FFB347", strength=1.5)
        brass = builder.material("Brass", "#D9A441", 0.35, 0.9)
        iron = builder.material("Iron", "#3B4152", 0.5, 0.6)
        glow = builder.material("Lamp Glass", "#FFF1CC", 0.4, emissive="#FFD27A", strength=0)
        glass = builder.material("Window", "#9ED8FF", 0.15, emissive="#3C5A70")
        stone = builder.material("Stone", "#9C8F88", 0.9)
        leaves = builder.material("Leaves", "#5CB85C", 0.9)

        beams = builder.material("Beams", "#6B4630", 0.8)
        trim = builder.material("Trim", "#FFF6E0", 0.7)
        frame = ToyParts.door(0.38, 0.56, (0, 0.165, 0.67))["frame"]
        windows = [ToyParts.window(0.3, 0.3, (x, 0.77, 0.66)) for x in (-0.52, 0.52)]
        house = [
            (ToyParts.meadow(1.35), grass),
            (MeshShape.place(MeshShape.box((1.6, 1.0, 1.3)), (0, 0.6, 0)), walls),
            (MeshShape.place(ModelFiles.gables(), (0, 0.1, 0)), walls),
            (MeshShape.place(ModelFiles.roof_slabs(1.9, 0.75, 1.6, 0.05), (0, 1.1, 0)), roof),
            (MeshShape.merge(MeshShape.place(ModelFiles.beams(), (0, 0.1, 0)), ToyParts.gable_trim(1.9, 0.75, 1.6, 1.1)), beams),
            (MeshShape.place(MeshShape.box((0.34, 0.52, 0.02)), (0, 0.43, 0.65)), room),
            (MeshShape.merge(*[pane["glass"] for pane in windows]), glass),
            (MeshShape.merge(frame, *[pane["frame"] for pane in windows]), trim),
            (MeshShape.merge(ToyParts.block((1.68, 0.14, 1.38), (0, 0.17, 0), 0.03), ToyParts.chimney((0.5, 1.3, -0.3), 0.52), ToyParts.block((0.56, 0.07, 0.28), (0, 0.13, 0.82))), stone),
            (ToyParts.lump([((-0.9, 0.27, 0.66), 0.21), ((-0.74, 0.21, 0.74), 0.15), ((-1.04, 0.21, 0.72), 0.14)]), leaves),
        ]
        door = ToyParts.door(0.38, 0.56, (0.19, 0, 0))
        leaf, knob = door["leaf"], door["knob"]
        post = MeshShape.merge(
            ToyParts.lathe([(0.0, 0.0), (0.1, 0.0), (0.1, 0.03), (0.05, 0.08), (0.03, 0.14), (0.026, 0.72), (0.05, 0.76), (0.09, 0.79), (0.09, 0.81), (0.0, 0.81)], 18),
            MeshShape.place(ToyParts.lathe([(0.0, 0.0), (0.14, 0.0), (0.14, 0.02), (0.06, 0.09), (0.02, 0.11), (0.03, 0.14), (0.0, 0.16)], 18), (0, 1.0, 0)),
            *[
                ToyParts.rod((0.08 * math.cos(turn), 0.8, 0.08 * math.sin(turn)), (0.1 * math.cos(turn), 1.0, 0.1 * math.sin(turn)), 0.009, 6)
                for turn in (index * math.pi / 2 + math.pi / 4 for index in range(4))
            ],
        )
        lantern = ToyParts.lathe([(0.0, 0.81), (0.06, 0.81), (0.075, 0.9), (0.08, 0.99), (0.0, 0.99)], 18)
        arrow = MeshShape.merge(
            ToyParts.rod((-0.2, 0.3, 0), (0.22, 0.3, 0), 0.013, 8),
            ToyParts.block((0.13, 0.14, 0.022), (-0.2, 0.3, 0), 0.01),
            MeshShape.place(MeshShape.roll(MeshShape.cone(0.06, 0.14, 12), -math.pi / 2), (0.2, 0.3, 0)),
            MeshShape.place(MeshShape.sphere(0.03, 8, 12), (0, 0.37, 0)),
        )
        children = [
            builder.node("House", mesh=builder.add_mesh("House", house)),
            builder.node("Door", mesh=builder.add_mesh("Door", [(leaf, paint), (knob, brass)]), translation=[-0.19, 0.165, 0.69]),
            builder.node("Lamp", mesh=builder.add_mesh("Lamp", [(post, iron), (lantern, glow)]), translation=[0.92, 0.1, 0.68]),
            builder.node("Vane", mesh=builder.add_mesh("Vane", [(MeshShape.cylinder(0.015, 0.36, 8), iron), (arrow, brass)]), translation=[-0.45, 1.84, 0]),
            builder.node("Lamp Light", translation=[0.92, 1.0, 0.68], extensions={"KHR_lights_punctual": {"light": 0}}),
        ]
        builder.document["extensions"] = {
            "KHR_lights_punctual": {"lights": [{"name": "Lamp", "type": "point", "color": Srgb.linear_factors("#FFD27A"), "intensity": 0, "range": 4}]},
            "KHR_interactivity": {"graphs": [ModelFiles.signal_graph(children[1], children[2], children[3], paint, glow)], "graph": 0},
        }
        root = builder.node("Signal Cottage")
        builder.adopt(root, children)
        builder.scene("Signal Cottage", [root])
        files["signal-cottage.glb"] = builder.glb()

    @staticmethod
    def screens_file(files: dict) -> None:
        """Adds two screens that play the clip of the video tests, `video/clip.mp4`, which stays in its own file: a television whose video plays by itself over and over, and a crank theater whose animation `Crank` turns the crank twice and moves the playhead of its video through the clip, over six seconds."""
        builder = GltfScene()
        builder.document["extensionsUsed"] = ["KHR_animation_pointer", "KHR_texture_video"]
        builder.document["extensions"] = {"KHR_texture_video": {"videos": [{"name": "Clip", "uri": "../video/clip.mp4", "mimeType": "video/mp4"}]}}
        card = builder.image(ModelFiles.test_card(), "image/png")
        sampler = builder.add("samplers", {"magFilter": ModelFiles.LINEAR, "minFilter": ModelFiles.LINEAR_MIPMAP_LINEAR, "wrapS": ModelFiles.CLAMP, "wrapT": ModelFiles.CLAMP})
        played = builder.add("textures", {"name": "Television Picture", "sampler": sampler, "source": card, "extensions": {"KHR_texture_video": {"source": 0, "autoplay": True, "loop": True}}})
        cranked = builder.add("textures", {"name": "Theater Picture", "sampler": sampler, "source": card, "extensions": {"KHR_texture_video": {"source": 0, "loop": True}}})

        coral = builder.material("Coral", "#E8674A", 0.45)
        teal = builder.material("Teal", "#2F8F8A", 0.5)
        cream = builder.material("Cream", "#F6E7C8", 0.6)
        dark = builder.material("Bezel", "#23263A", 0.35)
        wood = builder.material("Wood", "#8A5A3B", 0.75)
        brass = builder.material("Brass", "#D9A441", 0.35, 0.9)
        glow = builder.material("Television Screen", "#101018", 0.3, emissive="#FFFFFF", strength=2.6)
        builder.document["materials"][glow]["emissiveTexture"] = {"index": played}
        film = builder.material("Theater Screen", "#FFFFFF", 0.7, texture=cranked)

        picture = MeshShape.place(MeshShape.picture_plane(1.12, 0.63), (0, 0.07, 0.337))
        bezel = MeshShape.place(MeshShape.rounded_box((1.24, 0.75, 0.08), 0.035), (0, 0.07, 0.29))
        cabinet = MeshShape.rounded_box((1.44, 1.06, 0.6), 0.09, 6)
        knobs = [MeshShape.place(MeshShape.roll(MeshShape.cylinder(0.05, 0.05, 20, 0.042), -math.pi / 2), (x, -0.41, 0.295), yaw=-math.pi / 2) for x in (0.4, 0.55)]
        slats = [MeshShape.place(MeshShape.rounded_box((0.62, 0.02, 0.02), 0.009, 2), (-0.25, y, 0.3)) for y in (-0.44, -0.41, -0.38)]
        legs = [MeshShape.place(MeshShape.roll(MeshShape.cylinder(0.025, 0.4, 12, 0.045), side * 0.16), (side * 0.6, -0.88, z)) for side in (-1, 1) for z in (-0.18, 0.18)]
        rods = [MeshShape.place(MeshShape.roll(MeshShape.cylinder(0.012, 0.48, 10), -side * 0.5), (side * 0.03, 0.5, -0.05)) for side in (-1, 1)]
        tips = [MeshShape.place(MeshShape.sphere(0.035, 10, 14), (side * (0.03 + 0.48 * math.sin(0.5)), 0.5 + 0.48 * math.cos(0.5), -0.05)) for side in (-1, 1)]
        television = [
            (cabinet, coral),
            (bezel, dark),
            (picture, glow),
            (MeshShape.merge(*knobs, *slats, MeshShape.place(MeshShape.rounded_box((0.26, 0.06, 0.18), 0.025), (0, 0.54, -0.05))), cream),
            (MeshShape.merge(*legs), wood),
            (MeshShape.merge(*rods, *tips), brass),
        ]
        theater = [
            (cabinet, teal),
            (bezel, brass),
            (picture, film),
            (MeshShape.merge(MeshShape.place(MeshShape.rounded_box((1.2, 0.3, 0.5), 0.04), (0, -0.67, 0)), MeshShape.place(MeshShape.rounded_box((1.4, 0.08, 0.62), 0.03), (0, -0.84, 0))), wood),
            (MeshShape.merge(*slats, MeshShape.place(MeshShape.rounded_box((1.5, 0.09, 0.66), 0.04), (0, 0.54, 0))), cream),
        ]
        wheel = MeshShape.merge(MeshShape.roll(MeshShape.cylinder(0.26, 0.05, 40), -math.pi / 2), MeshShape.place(MeshShape.roll(MeshShape.cylinder(0.025, 0.16, 14), -math.pi / 2), (0.04, 0.18, 0)))
        crank = [(wheel, brass), (MeshShape.place(MeshShape.sphere(0.05, 12, 16), (0.22, 0.18, 0)), coral)]

        handle = builder.node("Crank", mesh=builder.add_mesh("Crank", crank), translation=[0.72, 0, 0])
        children = [
            builder.node("Television", mesh=builder.add_mesh("Television", television), translation=[-0.95, 0.884, 0]),
            builder.node("Theater", mesh=builder.add_mesh("Theater", theater), translation=[0.85, 0.88, 0], children=[handle]),
        ]
        root = builder.node("Screens")
        builder.adopt(root, children)
        builder.scene("Screens", [root])

        turns = [VectorMath.axis_angle((1, 0, 0), step * math.pi / 2) for step in range(9)]
        ModelFiles.animation(builder, "Crank", [(handle, "rotation", "LINEAR", [step * 0.75 for step in range(9)], turns)])
        animation = builder.document["animations"][0]
        animation["samplers"].append({"input": builder.accessor([0.0, 6.0], "float", "SCALAR"), "output": builder.accessor([0.0, 3.0], "float", "SCALAR", bounds=False), "interpolation": "LINEAR"})
        animation["channels"].append({"sampler": 1, "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": f"/textures/{cranked}/extensions/KHR_texture_video/playhead"}}}})
        files["screens.glb"] = builder.glb()

    @staticmethod
    def texture_node(graph: dict, operation: str, kind: str, **inputs: object) -> int:
        """Adds a node to a graph of `KHR_texture_procedurals` and returns its index. Each input is the index of the node whose result it reads, or a list of the numbers of its value, whose length gives the type, where three numbers are a color."""
        types = {1: "float", 2: "vector2", 3: "color3"}
        ports: dict = {}
        for name, value in inputs.items():
            port = {"nodetype": "input", "type": types[len(value)], "value": value} if isinstance(value, list) else {"nodetype": "input", "type": graph["nodes"][value]["type"], "node": value}
            ports[name] = port
        for name, whole in (("octaves", "integer"), ("style", "integer"), ("staggered", "boolean")):
            if name in ports:
                ports[name]["type"] = whole
        graph["nodes"].append({"nodetype": operation, "type": kind, "inputs": ports, "outputs": {"out": {"nodetype": "output", "type": kind}}})
        return len(graph["nodes"]) - 1

    @staticmethod
    def marble_graph() -> dict:
        """Returns the graph of cream marble with teal veins: the lines of a wave that a noise of six octaves bends."""
        node, linear = ModelFiles.texture_node, Srgb.linear_factors
        graph: dict = {"name": "Marble", "nodetype": "nodegraph", "type": "color3", "inputs": {}, "nodes": []}
        place = node(graph, "texcoord", "vector2")
        cloud = node(graph, "fractal2d", "float", texcoord=node(graph, "multiply", "vector2", in1=place, in2=[2.2, 2.2]), octaves=[6], amplitude=[2.2])
        along = node(graph, "dotproduct", "float", in1=place, in2=[9.0, 6.0])
        wave = node(graph, "absval", "float", **{"in": node(graph, "sin", "float", **{"in": node(graph, "add", "float", in1=along, in2=cloud)})})
        body = node(graph, "mix", "color3", fg=linear("#D9E3DA"), bg=linear("#FFF6E2"), mix=node(graph, "smoothstep", "float", **{"in": cloud}, low=[-1.2], high=[1.4]))
        vein = node(graph, "smoothstep", "float", **{"in": wave}, low=[0.0], high=[0.2])
        node(graph, "mix", "color3", fg=body, bg=linear("#2F7F86"), mix=vein)
        return ModelFiles.finish_graph(graph)

    @staticmethod
    def terrazzo_graph() -> dict:
        """Returns the graph of terrazzo: chips of three colors in cream cement, each chip a cell of a noise with a size and a color of its own."""
        node, linear = ModelFiles.texture_node, Srgb.linear_factors
        graph: dict = {"name": "Terrazzo", "nodetype": "nodegraph", "type": "color3", "inputs": {}, "nodes": []}
        place = node(graph, "multiply", "vector2", in1=node(graph, "texcoord", "vector2"), in2=[9.0, 9.0])
        distance = node(graph, "worleynoise2d", "float", texcoord=place, style=[0])
        chance = node(graph, "worleynoise2d", "float", texcoord=place, style=[1])
        warm = node(graph, "ifgreater", "color3", value1=chance, value2=[0.66], in1=linear("#E8674A"), in2=linear("#D9A441"))
        chip = node(graph, "ifgreater", "color3", value1=chance, value2=[0.33], in1=warm, in2=linear("#2F8F8A"))
        size = node(graph, "add", "float", in1=[0.24], in2=node(graph, "multiply", "float", in1=chance, in2=[0.2]))
        edge = node(graph, "smoothstep", "float", **{"in": node(graph, "subtract", "float", in1=distance, in2=size)}, low=[-0.012], high=[0.012])
        node(graph, "mix", "color3", fg=linear("#F6E7C8"), bg=chip, mix=edge)
        return ModelFiles.finish_graph(graph)

    @staticmethod
    def tile_graph() -> dict:
        """Returns the graph of a floor of glazed hexagons in rows that interlock, whose glaze a noise shades."""
        node, linear = ModelFiles.texture_node, Srgb.linear_factors
        graph: dict = {"name": "Tiles", "nodetype": "nodegraph", "type": "color3", "inputs": {}, "nodes": []}
        place = node(graph, "texcoord", "vector2")
        cloud = node(graph, "fractal2d", "float", texcoord=node(graph, "multiply", "vector2", in1=place, in2=[7.0, 7.0]), octaves=[4])
        glaze = node(graph, "mix", "color3", fg=linear("#7FC8BD"), bg=linear("#2F8F8A"), mix=node(graph, "smoothstep", "float", **{"in": cloud}, low=[-0.7], high=[0.7]))
        tile = node(graph, "tiledhexagons", "float", texcoord=place, uvtiling=[5.0, 5.0], staggered=[True], size=[0.92])
        node(graph, "mix", "color3", fg=glaze, bg=linear("#F6E7C8"), mix=tile)
        return ModelFiles.finish_graph(graph)

    @staticmethod
    def boards_file(files: dict) -> None:
        """Adds three boards on wooden feet, whose pictures the graphs of `KHR_texture_procedurals` describe: marble, terrazzo and glazed tiles, each with one gray pixel for readers without the extension."""
        builder = GltfScene()
        builder.document["extensionsUsed"] = ["EXT_texture_procedurals_mx_1_39", "KHR_texture_procedurals"]
        graphs = [ModelFiles.marble_graph(), ModelFiles.terrazzo_graph(), ModelFiles.tile_graph()]
        builder.document["extensions"] = {"KHR_texture_procedurals": {"procedurals": graphs}}
        gray = Image.blank(1, 1)
        gray.pixels[:] = bytes((150, 150, 150, 255))
        fallback = builder.add("textures", {"name": "Fallback", "source": builder.image(gray.encode(6), "image/png")})

        # The materials of the pictures come first, in the order of the boards.
        paints = []
        for index, graph in enumerate(graphs):
            paints.append(builder.material(graph["name"], "#FFFFFF", (0.25, 0.45, 0.2)[index], texture=fallback))
            texture = builder.document["materials"][paints[index]]["pbrMetallicRoughness"]["baseColorTexture"]
            texture["extensions"] = {"KHR_texture_procedurals": {"index": index, "output": "out"}}
        wood = builder.material("Wood", "#B07A45", 0.7)
        trims = [builder.material(f"{name} Frame", color, 0.5) for name, color in (("Marble", "#F6E7C8"), ("Terrazzo", "#E8674A"), ("Tiles", "#2F8F8A"))]
        frame = MeshShape.place(MeshShape.rounded_box((1.24, 1.24, 0.12), 0.05, 3), (0, 0.74, 0))
        picture = MeshShape.place(MeshShape.picture_plane(1.08, 1.08), (0, 0.74, 0.0605))
        feet = MeshShape.merge(*(MeshShape.place(MeshShape.rounded_box((0.14, 0.14, 0.44), 0.035, 2), (side * 0.42, 0.07, 0)) for side in (-1, 1)))
        children = []
        for index, graph in enumerate(graphs):
            mesh = builder.add_mesh(graph["name"], [(frame, trims[index]), (picture, paints[index]), (feet, wood)])
            children.append(builder.node(graph["name"], mesh=mesh, translation=[1.45 * (index - 1), 0, 0]))
        root = builder.node("Boards")
        builder.adopt(root, children)
        builder.scene("Boards", [root])
        files["boards.glb"] = builder.glb()

    @staticmethod
    def chest_file(files: dict) -> None:
        """Adds a music chest that plays `audio/music/lively-loop.mp3`, which stays in its own file, from its place through a graph of `KHR_audio_graph`, a lowpass and a gain. The animation `Lid` opens the lid over one second and moves the frequency of the lowpass and the gain with it, so the song sounds muffled under the lid and clear once it is open."""
        builder = GltfScene()
        builder.document["extensionsUsed"] = ["KHR_animation_pointer", "KHR_audio_emitter", "KHR_audio_graph"]
        cutoffs, levels = [260.0, 900.0, 2600.0, 6500.0, 14000.0], [0.35, 0.5, 0.65, 0.8, 0.9]
        builder.document["extensions"] = {
            "KHR_audio_emitter": {
                "audio": [{"name": "Song", "uri": "../audio/music/lively-loop.mp3", "mimeType": "audio/mpeg"}],
                "sources": [{"name": "Song", "audio": 0, "loop": True, "autoPlay": True}],
                "emitters": [{"name": "Chest", "type": "positional", "positional": {"refDistance": 1.5}}],
            },
            "KHR_audio_graph": {
                "graphs": [
                    {
                        "name": "Lid",
                        "nodes": [{"kind": "lowpass", "label": "Wood", "params": {"frequency": cutoffs[0]}}, {"kind": "gain", "label": "Level", "params": {"gain": levels[0]}}],
                        "connections": [{"from": {"node": 0}, "to": {"node": 1}}],
                        "inputs": [{"source": 0, "node": 0}],
                        "outputs": [{"node": 1, "emitter": 0}],
                    }
                ]
            },
        }

        wood = builder.material("Wood", "#9A6440", 0.7)
        coral = builder.material("Coral", "#E8674A", 0.5)
        brass = builder.material("Brass", "#D9A441", 0.35, 0.9)
        steel = builder.material("Steel", "#D6D9DE", 0.3, 0.9)
        walls = [
            MeshShape.place(MeshShape.rounded_box((1.2, 0.08, 0.8), 0.03), (0, 0.04, 0)),
            *[MeshShape.place(MeshShape.rounded_box((1.2, 0.6, 0.08), 0.03), (0, 0.3, z)) for z in (-0.36, 0.36)],
            *[MeshShape.place(MeshShape.rounded_box((0.08, 0.6, 0.8), 0.03), (x, 0.3, 0)) for x in (-0.56, 0.56)],
        ]
        fittings = [
            *[MeshShape.place(MeshShape.rounded_box((0.16, 0.16, 0.16), 0.045), (x, 0.08, z)) for x in (-0.54, 0.54) for z in (-0.34, 0.34)],
            MeshShape.place(MeshShape.rounded_box((0.2, 0.2, 0.04), 0.018), (0, 0.47, 0.41)),
        ]
        cover = MeshShape.merge(MeshShape.place(MeshShape.rounded_box((1.26, 0.14, 0.86), 0.05), (0, 0.07, 0.4)), MeshShape.place(MeshShape.rounded_box((1.12, 0.14, 0.62), 0.06), (0, 0.17, 0.4)))
        bands = [MeshShape.place(MeshShape.rounded_box((0.1, 0.285, 0.885), 0.05), (x, 0.1125, 0.4)) for x in (-0.38, 0.38)]
        barrel = MeshShape.place(MeshShape.roll(MeshShape.cylinder(0.15, 0.86, 40), -math.pi / 2), (-0.43, 0, 0))
        pins = []
        for index in range(28):
            angle = index * 2.4
            pins.append(MeshShape.place(MeshShape.sphere(0.022, 6, 10), (-0.38 + 0.76 * index / 27, 0.152 * math.cos(angle), 0.152 * math.sin(angle))))

        lid = builder.node("Lid", mesh=builder.add_mesh("Lid", [(cover, coral), (MeshShape.merge(*bands), brass)]), translation=[0, 0.6, -0.4])
        drum = builder.node("Drum", mesh=builder.add_mesh("Drum", [(barrel, brass), (MeshShape.merge(*pins), steel)]), translation=[0, 0.36, -0.04])
        comb = MeshShape.place(MeshShape.rounded_box((0.86, 0.03, 0.2), 0.012), (0, 0.36, 0.23))
        chest = builder.node(
            "Chest",
            mesh=builder.add_mesh("Chest", [(MeshShape.merge(*walls), wood), (MeshShape.merge(*fittings), brass), (comb, steel)]),
            children=[lid, drum],
            extensions={"KHR_audio_emitter": {"emitter": 0}},
        )
        builder.scene("Chest", [chest])

        times = [step * 0.25 for step in range(5)]
        ModelFiles.animation(builder, "Lid", [(lid, "rotation", "LINEAR", times, [VectorMath.axis_angle((1, 0, 0), -1.8 * time) for time in times])])
        animation = builder.document["animations"][0]
        for values, pointer in ((cutoffs, "0/params/frequency"), (levels, "1/params/gain")):
            animation["channels"].append(
                {"sampler": len(animation["samplers"]), "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": f"/extensions/KHR_audio_graph/graphs/0/nodes/{pointer}"}}}}
            )
            animation["samplers"].append({"input": builder.accessor(times, "float", "SCALAR"), "output": builder.accessor(values, "float", "SCALAR", bounds=False), "interpolation": "LINEAR"})
        files["chest.glb"] = builder.glb()

    @staticmethod
    def vase_profile(points: tuple, share: float) -> tuple[float, float]:
        """Returns the radius and the height of a vase at a share of its profile, on a smooth curve through its points."""
        place = share * (len(points) - 1)
        index = min(int(place), len(points) - 2)
        t = place - index
        around = [points[max(0, min(len(points) - 1, index + step))] for step in (-1, 0, 1, 2)]
        weights = (-0.5 * t + t * t - 0.5 * t**3, 1 - 2.5 * t * t + 1.5 * t**3, 0.5 * t + 2 * t * t - 1.5 * t**3, -0.5 * t * t + 0.5 * t**3)
        return tuple(sum(weight * point[axis] for weight, point in zip(weights, around, strict=True)) for axis in (0, 1))

    @staticmethod
    def vase_point(vase: tuple, share: float, turn: float) -> tuple:
        """Returns a point of the wall of a vase, whose flutes are deepest at the belly and fade toward the foot and the rim."""
        _, points, flutes, depth, _ = vase
        radius, height = ModelFiles.vase_profile(points, share)
        radius *= 1 - depth * math.sin(math.pi * share) ** 2 * (0.5 - 0.5 * math.cos(2 * math.pi * flutes * turn))
        angle = 2 * math.pi * turn
        return (radius * math.cos(angle), height, -radius * math.sin(angle))

    @staticmethod
    def vase_mesh(vase: tuple) -> dict:
        """Returns the wall of a vase with the smooth normals of its curves, without its foot and its mouth."""
        rings, segments = ModelFiles.VASE_RINGS, ModelFiles.VASE_SEGMENTS
        mesh = MeshShape.empty()
        step = 1.0e-3
        for ring in range(rings + 1):
            share = ring / rings
            low, high = max(0.0, share - step), min(1.0, share + step)
            for segment in range(segments + 1):
                turn = segment / segments
                up = tuple(b - a for a, b in zip(ModelFiles.vase_point(vase, low, turn), ModelFiles.vase_point(vase, high, turn), strict=True))
                around = tuple(b - a for a, b in zip(ModelFiles.vase_point(vase, share, turn - step), ModelFiles.vase_point(vase, share, turn + step), strict=True))
                mesh["positions"].append(ModelFiles.vase_point(vase, share, turn))
                mesh["normals"].append(VectorMath.normalize(VectorMath.cross(around, up)))
                mesh["uvs"].append((turn, 1 - share))
        for ring in range(rings):
            for segment in range(segments):
                first = ring * (segments + 1) + segment
                above = first + segments + 1
                mesh["indices"].extend((first, first + 1, above + 1, first, above + 1, above))
        return mesh

    @staticmethod
    def vase_ends(vase: tuple) -> dict:
        """Returns the flat foot of a vase and the bowl that closes its mouth below the rim."""
        _, points, _, _, _ = vase
        (foot, _), (mouth, top) = points[0], points[-1]
        ends = MeshShape.empty()
        for rings in (((foot, 0.0), (0.0, 0.0)), ((mouth, top), (mouth * 0.92, top + 0.012), (mouth * 0.82, top - 0.01), (mouth * 0.6, top - 0.09), (0.0, top - 0.12))):
            for (outer, start), (inner, end) in itertools.pairwise(rings):
                first = len(ends["positions"])
                normal = (0.0, -1.0, 0.0) if len(rings) == 2 else VectorMath.normalize((start - end, outer - inner, 0.0))
                for segment in range(ModelFiles.VASE_SEGMENTS + 1):
                    angle = 2 * math.pi * segment / ModelFiles.VASE_SEGMENTS
                    side, front = math.cos(angle), -math.sin(angle)
                    for radius, height in ((outer, start), (inner, end)):
                        ends["positions"].append((radius * side, height, radius * front))
                        ends["normals"].append((normal[0] * side, normal[1], normal[0] * front))
                        ends["uvs"].append((0.5, 0.01))
                for segment in range(ModelFiles.VASE_SEGMENTS):
                    low, high, next_low, next_high = (first + 2 * segment + corner for corner in range(4))
                    corners = (low, next_low, next_high, low, next_high, high)
                    ends["indices"].extend(reversed(corners) if len(rings) == 2 else corners)
        return ends

    @staticmethod
    def vase_picture(index: int, colors: tuple) -> bytes:
        """Returns the glaze of a vase as a PNG image: a belly of scales, leaves, waves or flowers between a zigzag and a row of beads, with thin lines of the trim between the bands, painted at twice its size and halved so its edges are smooth."""
        side = 2 * ModelFiles.VASE_TEXELS
        glaze, pattern, trim = (numpy.array([int(color[place : place + 2], 16) for place in (1, 3, 5)], numpy.uint8) for color in colors)
        turn, height = numpy.meshgrid((numpy.arange(side) + 0.5) / side, (numpy.arange(side) + 0.5) / side)
        pixels = numpy.empty((side, side, 4), numpy.uint8)
        pixels[..., :3], pixels[..., 3] = glaze, 255

        zigzag = numpy.abs((turn * 24) % 1 - 0.5) * 2
        across = (height - 0.15) / 0.09
        pixels[(across > 0) & (across < 1) & (across > zigzag * 0.8 + 0.1), :3] = pattern
        beads = numpy.hypot((turn * 32) % 1 - 0.5, (height - 0.8) * 32 * 0.45)
        pixels[beads < 0.34, :3] = pattern
        pixels[beads < 0.14, :3] = trim

        belly = (height > 0.28) & (height < 0.72)
        row, column = (height - 0.28) / 0.44, turn
        if index == 0:
            shifted = numpy.floor(row * 8) % 2 * 0.5
            scale = numpy.hypot((column * 16 + shifted) % 1 - 0.5, (row * 8) % 1)
            motif, line = scale < 0.42, (scale > 0.46) & (scale < 0.52)
        elif index == 1:
            leaf = numpy.abs((column * 12 + numpy.floor(row * 4) % 2 * 0.5) % 1 - 0.5) - 0.34 * numpy.sin(numpy.pi * ((row * 4) % 1))
            motif, line = leaf < -0.05, numpy.abs((column * 12 + numpy.floor(row * 4) % 2 * 0.5) % 1 - 0.5) < 0.02
        elif index == 2:
            wave = (row * 9 + 0.35 * numpy.sin(2 * numpy.pi * column * 10)) % 1
            motif, line = wave < 0.42, (wave > 0.62) & (wave < 0.7)
        else:
            x, y = (column * 10 + numpy.floor(row * 4) % 2 * 0.5) % 1 - 0.5, (row * 4) % 1 - 0.5
            petals = numpy.hypot(x, y) - 0.3 - 0.1 * numpy.cos(6 * numpy.arctan2(y, x))
            motif, line = petals < 0, numpy.hypot(x, y) < 0.11
        pixels[belly & motif, :3] = pattern
        pixels[belly & line, :3] = trim
        for edge, half in ((0.1, 0.02), (0.13, 0.005), (0.26, 0.005), (0.74, 0.005), (0.86, 0.005), (0.95, 0.05), (0.02, 0.02)):
            pixels[numpy.abs(height - edge) < half, :3] = trim

        image = Image.blank(side, side)
        image.pixels[:] = pixels.tobytes()
        return image.halved().encode()

    @staticmethod
    def vases_file(files: dict) -> None:
        """Adds the four glazed vases side by side, each a mesh and a picture of its own. The profile `streamed` of `haylen.json` gives them their levels of detail and their mip levels."""
        builder = GltfScene()
        sampler = builder.add("samplers", {"magFilter": ModelFiles.LINEAR, "minFilter": ModelFiles.LINEAR_MIPMAP_LINEAR, "wrapS": ModelFiles.REPEAT, "wrapT": ModelFiles.CLAMP})
        nodes = []
        for index, vase in enumerate(ModelFiles.VASES):
            name, colors = vase[0], vase[4]
            texture = builder.add("textures", {"name": f"{name} Glaze", "source": builder.image(ModelFiles.vase_picture(index, colors), "image/png"), "sampler": sampler})
            glaze = builder.material(f"{name} Glaze", "#FFFFFF", 0.25, texture=texture)
            mesh = builder.add_mesh(name, [(MeshShape.merge(ModelFiles.vase_mesh(vase), ModelFiles.vase_ends(vase)), glaze)])
            nodes.append(builder.node(name, mesh=mesh, translation=[1.1 * (index - 1.5), 0, 0]))
        builder.scene("Vases", nodes)
        files["streamed/vases.glb"] = builder.glb()

    @staticmethod
    def finish_graph(graph: dict) -> dict:
        """Gives a graph of a texture its output, the result of its last node."""
        graph["outputs"] = {"out": {"nodetype": "output", "type": "color3", "node": len(graph["nodes"]) - 1, "output": "out"}}
        return graph

    @staticmethod
    def avif_texture(document: dict) -> None:
        """Gives the block a texture whose only image is an AVIF image, which the file requires."""
        document["extensionsUsed"] = ["EXT_texture_avif"]
        document["extensionsRequired"] = ["EXT_texture_avif"]
        document["images"] = [{"uri": "block.avif"}]
        document["textures"] = [{"extensions": {"EXT_texture_avif": {"source": 0}}}]
        document["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"] = {"index": 0}

    @staticmethod
    def broken_files(files: dict) -> None:
        """Adds the broken files of the refusals, each a small block with the one mistake its name says, and a PNG image named as a GLB file."""
        builder = GltfScene()
        material = builder.material("Block", "#8FB0FF", 0.6)
        mesh = builder.add_mesh("Block", [(MeshShape.box((1, 1, 1)), material)])
        builder.node("Block", mesh=mesh)
        builder.scene("Block", [0])
        base = json.loads(builder.embedded())
        variants = {
            "missing-accessor.gltf": ("meshes", {"indices": 9}),
            "missing-buffer.gltf": ("buffers", {"uri": "block.bin"}),
            "outside-package.gltf": ("buffers", {"uri": "../../../outside.bin"}),
        }
        for name, (section, change) in variants.items():
            document = json.loads(json.dumps(base))
            target = document[section][0]["primitives"][0] if section == "meshes" else document[section][0]
            target.update(change)
            files["broken/" + name] = GltfBuilder.text(document)
        document = json.loads(json.dumps(base))
        document["nodes"] += [{"name": "First", "children": [2]}, {"name": "Second", "children": [1]}]
        files["broken/node-loop.gltf"] = GltfBuilder.text(document)
        document = json.loads(json.dumps(base))
        ModelFiles.avif_texture(document)
        files["broken/avif-texture.gltf"] = GltfBuilder.text(document)
        files["broken/not-a-model.glb"] = ModelFiles.roof_tiles()

    @staticmethod
    def write() -> dict:
        files: dict = {}
        ModelFiles.cottage_files(files)
        ModelFiles.materials_file(files)
        ModelFiles.textures_file(files)
        ModelFiles.campsite_file(files)
        ModelFiles.crane_file(files)
        ModelFiles.windmill_file(files)
        ModelFiles.signal_cottage_file(files)
        ModelFiles.screens_file(files)
        ModelFiles.boards_file(files)
        ModelFiles.chest_file(files)
        ModelFiles.vases_file(files)
        ModelFiles.broken_files(files)
        return files

    @staticmethod
    def main() -> None:
        for name, data in ModelFiles.write().items():
            path = ModelFiles.CONTENT / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        print(f"Wrote the glTF files of the tests of 3D models in `{ModelFiles.CONTENT}`.")


if __name__ == "__main__":
    ModelFiles.main()
