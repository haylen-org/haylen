"""Writes the glTF files of the tests of 3D models into `content/models-3d/`, made for the project in the chunky toy style of the samples.

The files are a cottage as a GLB file and as a `.gltf` file with its buffer and its roof texture beside it, a grid of spheres from smooth to rough and from plastic to metal, blocks that show the samplers of their textures and a WebP texture, a campsite with the cameras and the lights of its file, a crane whose parts hang from each other, a windmill and a sheep with the animations of their file, a cottage whose behavior graph opens its door, lights its lamp and turns its weather vane, a television and a crank theater whose screens play the clip of the video tests, three boards whose pictures procedural graphs paint, and the broken files that the reader refuses. The tool encodes the WebP image itself as lossless WebP, whose channels each take at most two values, so each one is a simple prefix code of WebP. Run it from the repository with `uv run samples/tests/tools/models-3d/write-models.py`. The same run always writes the same files.
"""

import itertools
import json
import math
import struct
from pathlib import Path
from typing import ClassVar

from haylen_art.gltf_builder import GltfBuilder
from haylen_art.png_image import Image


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
    # The two values that each channel of the WebP image takes, and its colors by letter.
    WEBP_COLORS: ClassVar[dict[str, tuple[int, int, int]]] = {
        "s": (60, 200, 230),
        "y": (240, 200, 70),
        "r": (240, 90, 70),
        "w": (240, 200, 230),
        "d": (60, 90, 70),
        "m": (240, 90, 230),
    }

    @staticmethod
    def linear(color: str) -> list[float]:
        """Returns the linear red, green and blue of a color of sRGB written as `#RRGGBB`, as glTF stores colors."""
        channels = [int(color[index : index + 2], 16) / 255 for index in (1, 3, 5)]
        return [round(value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4, 5) for value in channels]

    @staticmethod
    def normalize(vector: tuple) -> tuple:
        length = math.sqrt(sum(component * component for component in vector))
        return tuple(component / length for component in vector)

    @staticmethod
    def cross(a: tuple, b: tuple) -> tuple:
        return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])

    @staticmethod
    def dot(a: tuple, b: tuple) -> float:
        return sum(x * y for x, y in zip(a, b, strict=True))

    @staticmethod
    def empty() -> dict:
        return {"positions": [], "normals": [], "uvs": [], "indices": []}

    @staticmethod
    def polygon(mesh: dict, points: list, uv_size: float = 1.0) -> None:
        """Adds a flat polygon whose corners run counter-clockwise seen from its front, with texture coordinates laid along its first edge, one repeat for each `uv_size` meters."""
        first = tuple(points[1][axis] - points[0][axis] for axis in range(3))
        second = tuple(points[2][axis] - points[0][axis] for axis in range(3))
        normal = ModelFiles.normalize(ModelFiles.cross(first, second))
        tangent = ModelFiles.normalize(first)
        bitangent = ModelFiles.cross(normal, tangent)
        base = len(mesh["positions"])
        for point in points:
            mesh["positions"].append(tuple(point))
            mesh["normals"].append(normal)
            mesh["uvs"].append((ModelFiles.dot(point, tangent) / uv_size, -ModelFiles.dot(point, bitangent) / uv_size))
        for index in range(1, len(points) - 1):
            mesh["indices"].extend((base, base + index, base + index + 1))

    @staticmethod
    def box(size: tuple, tile: float = 1.0) -> dict:
        """Returns a box of the size around its middle, each face with its own normal and texture coordinates from 0 to `tile`."""
        mesh = ModelFiles.empty()
        faces = [((1, 0, 0), (0, 0, -1)), ((-1, 0, 0), (0, 0, 1)), ((0, 1, 0), (1, 0, 0)), ((0, -1, 0), (1, 0, 0)), ((0, 0, 1), (1, 0, 0)), ((0, 0, -1), (-1, 0, 0))]
        for normal, tangent in faces:
            bitangent = ModelFiles.cross(normal, tangent)
            base = len(mesh["positions"])
            for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                point = tuple((0.5 * normal[axis] + (u - 0.5) * tangent[axis] + (v - 0.5) * bitangent[axis]) * size[axis] for axis in range(3))
                mesh["positions"].append(point)
                mesh["normals"].append(tuple(float(value) for value in normal))
                mesh["uvs"].append((u * tile, (1 - v) * tile))
            mesh["indices"].extend((base, base + 1, base + 2, base, base + 2, base + 3))
        return mesh

    @staticmethod
    def rounded_box(size: tuple, radius: float, segments: int = 4) -> dict:
        """Returns a box around its middle whose edges and corners are rounded with the radius, each corner in `segments` steps on every face that meets there."""
        mesh = ModelFiles.empty()
        inner = tuple(length / 2 - radius for length in size)
        steps = [radius * math.tan(math.pi / 4 * step / segments) for step in range(segments + 1)]
        for axis, side in itertools.product(range(3), (1, -1)):
            first, second = (axis + 1) % 3, (axis + 2) % 3
            columns = [-inner[first] - step for step in reversed(steps)] + [inner[first] + step for step in steps]
            rows = [-inner[second] - step for step in reversed(steps)] + [inner[second] + step for step in steps]
            base = len(mesh["positions"])
            for row, column in itertools.product(rows, columns):
                outer = [0.0, 0.0, 0.0]
                outer[axis], outer[first], outer[second] = side * (inner[axis] + radius), column, row
                core = [min(max(value, -limit), limit) for value, limit in zip(outer, inner, strict=True)]
                normal = ModelFiles.normalize(tuple(value - middle for value, middle in zip(outer, core, strict=True)))
                mesh["positions"].append(tuple(middle + radius * component for middle, component in zip(core, normal, strict=True)))
                mesh["normals"].append(normal)
                mesh["uvs"].append((column / size[first] + 0.5, 0.5 - row / size[second]))
            width = len(columns)
            for row, column in itertools.product(range(len(rows) - 1), range(width - 1)):
                corner = base + row * width + column
                mesh["indices"].extend((corner, corner + 1, corner + width + 1) if side > 0 else (corner, corner + width + 1, corner + 1))
                mesh["indices"].extend((corner, corner + width + 1, corner + width) if side > 0 else (corner, corner + width, corner + width + 1))
        return mesh

    @staticmethod
    def picture_plane(width: float, height: float) -> dict:
        """Returns a flat rectangle around its middle that faces along `z` and shows one whole picture."""
        mesh = ModelFiles.empty()
        for u, v in ((0, 1), (1, 1), (1, 0), (0, 0)):
            mesh["positions"].append(((u - 0.5) * width, (0.5 - v) * height, 0.0))
            mesh["normals"].append((0.0, 0.0, 1.0))
            mesh["uvs"].append((float(u), float(v)))
        mesh["indices"].extend((0, 1, 2, 0, 2, 3))
        return mesh

    @staticmethod
    def prism(width: float, height: float, depth: float, uv_size: float = 1.0) -> dict:
        """Returns a roof: a prism of the width along `x` whose ridge runs along `x` at the height over the middle of its depth, standing on `y` 0."""
        mesh = ModelFiles.empty()
        x, z = width / 2, depth / 2
        ModelFiles.polygon(mesh, [(-x, 0, z), (x, 0, z), (x, height, 0), (-x, height, 0)], uv_size)
        ModelFiles.polygon(mesh, [(x, 0, -z), (-x, 0, -z), (-x, height, 0), (x, height, 0)], uv_size)
        ModelFiles.polygon(mesh, [(-x, 0, -z), (-x, 0, z), (-x, height, 0)], uv_size)
        ModelFiles.polygon(mesh, [(x, 0, z), (x, 0, -z), (x, height, 0)], uv_size)
        ModelFiles.polygon(mesh, [(-x, 0, -z), (x, 0, -z), (x, 0, z), (-x, 0, z)], uv_size)
        return mesh

    @staticmethod
    def cylinder(radius: float, height: float, segments: int, top_radius: float | None = None) -> dict:
        """Returns a cylinder standing on `y` 0, or a cone cut flat at the top when `top_radius` differs from `radius`, with its sides and its caps."""
        top_radius = radius if top_radius is None else top_radius
        mesh = ModelFiles.empty()
        slope = (radius - top_radius) / height
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            normal = ModelFiles.normalize((math.cos(angle), slope, -math.sin(angle)))
            for level, ring in ((0.0, radius), (height, top_radius)):
                mesh["positions"].append((ring * math.cos(angle), level, -ring * math.sin(angle)))
                mesh["normals"].append(normal)
                mesh["uvs"].append((index / segments, 1 - level / height))
        for index in range(segments):
            low, high, next_low, next_high = 2 * index, 2 * index + 1, 2 * index + 2, 2 * index + 3
            mesh["indices"].extend((low, next_low, next_high, low, next_high, high))
        for level, ring, normal in ((height, top_radius, (0.0, 1.0, 0.0)), (0.0, radius, (0.0, -1.0, 0.0))):
            if ring <= 0:
                continue
            center = len(mesh["positions"])
            mesh["positions"].append((0.0, level, 0.0))
            mesh["normals"].append(normal)
            mesh["uvs"].append((0.5, 0.5))
            for index in range(segments + 1):
                angle = 2 * math.pi * index / segments
                mesh["positions"].append((ring * math.cos(angle), level, -ring * math.sin(angle)))
                mesh["normals"].append(normal)
                mesh["uvs"].append((0.5 + 0.5 * math.cos(angle), 0.5 + 0.5 * math.sin(angle)))
            for index in range(segments):
                first, second = center + 1 + index, center + 2 + index
                mesh["indices"].extend((center, first, second) if normal[1] > 0 else (center, second, first))
        return mesh

    @staticmethod
    def cone(radius: float, height: float, segments: int) -> dict:
        """Returns a cone standing on `y` 0, whose tip takes one vertex for each side so its sides stay smooth."""
        mesh = ModelFiles.empty()
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            normal = ModelFiles.normalize((height * math.cos(angle), radius, -height * math.sin(angle)))
            mesh["positions"].append((radius * math.cos(angle), 0.0, -radius * math.sin(angle)))
            mesh["normals"].append(normal)
            mesh["uvs"].append((index / segments, 1.0))
        for index in range(segments):
            angle = 2 * math.pi * (index + 0.5) / segments
            mesh["positions"].append((0.0, height, 0.0))
            mesh["normals"].append(ModelFiles.normalize((height * math.cos(angle), radius, -height * math.sin(angle))))
            mesh["uvs"].append(((index + 0.5) / segments, 0.0))
            mesh["indices"].extend((index, index + 1, segments + 1 + index))
        center = len(mesh["positions"])
        mesh["positions"].append((0.0, 0.0, 0.0))
        mesh["normals"].append((0.0, -1.0, 0.0))
        mesh["uvs"].append((0.5, 0.5))
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            mesh["positions"].append((radius * math.cos(angle), 0.0, -radius * math.sin(angle)))
            mesh["normals"].append((0.0, -1.0, 0.0))
            mesh["uvs"].append((0.5 + 0.5 * math.cos(angle), 0.5 + 0.5 * math.sin(angle)))
        for index in range(segments):
            mesh["indices"].extend((center, center + 2 + index, center + 1 + index))
        return mesh

    @staticmethod
    def sphere(radius: float, rings: int, segments: int) -> dict:
        """Returns a sphere around its middle made of rings from the top to the bottom, without the flat triangles at its poles."""
        mesh = ModelFiles.empty()
        for ring in range(rings + 1):
            polar = math.pi * ring / rings
            for index in range(segments + 1):
                angle = 2 * math.pi * index / segments
                normal = (math.sin(polar) * math.cos(angle), math.cos(polar), -math.sin(polar) * math.sin(angle))
                mesh["positions"].append(tuple(radius * value for value in normal))
                mesh["normals"].append(ModelFiles.normalize(normal) if ring not in (0, rings) else (0.0, math.cos(polar), 0.0))
                mesh["uvs"].append((index / segments, ring / rings))
        for ring in range(rings):
            for index in range(segments):
                upper, lower = ring * (segments + 1) + index, (ring + 1) * (segments + 1) + index
                if ring > 0:
                    mesh["indices"].extend((lower, upper + 1, upper))
                if ring < rings - 1:
                    mesh["indices"].extend((lower, lower + 1, upper + 1))
        return mesh

    @staticmethod
    def place(mesh: dict, offset: tuple = (0, 0, 0), scale: tuple = (1, 1, 1), yaw: float = 0.0) -> dict:
        """Returns the mesh scaled, turned around `y` and moved, with normals that stay at right angles to its surface."""
        cosine, sine = math.cos(yaw), math.sin(yaw)
        result = ModelFiles.empty()
        for point, normal in zip(mesh["positions"], mesh["normals"], strict=True):
            x, y, z = (point[axis] * scale[axis] for axis in range(3))
            result["positions"].append((x * cosine + z * sine + offset[0], y + offset[1], -x * sine + z * cosine + offset[2]))
            nx, ny, nz = ModelFiles.normalize(tuple(normal[axis] / scale[axis] for axis in range(3)))
            result["normals"].append((nx * cosine + nz * sine, ny, -nx * sine + nz * cosine))
        result["uvs"] = list(mesh["uvs"])
        result["indices"] = list(mesh["indices"])
        return result

    @staticmethod
    def roll(mesh: dict, angle: float) -> dict:
        """Returns the mesh turned around the `z` axis."""
        cosine, sine = math.cos(angle), math.sin(angle)
        result = ModelFiles.empty()
        for point, normal in zip(mesh["positions"], mesh["normals"], strict=True):
            result["positions"].append((point[0] * cosine - point[1] * sine, point[0] * sine + point[1] * cosine, point[2]))
            result["normals"].append((normal[0] * cosine - normal[1] * sine, normal[0] * sine + normal[1] * cosine, normal[2]))
        result["uvs"] = list(mesh["uvs"])
        result["indices"] = list(mesh["indices"])
        return result

    @staticmethod
    def merge(*meshes: dict) -> dict:
        result = ModelFiles.empty()
        for mesh in meshes:
            base = len(result["positions"])
            for key in ("positions", "normals", "uvs"):
                result[key].extend(mesh[key])
            result["indices"].extend(index + base for index in mesh["indices"])
        return result

    @staticmethod
    def primitive(builder: GltfBuilder, mesh: dict, material: int) -> dict:
        """Adds the accessors of a mesh and returns its primitive with the material, which other primitives may copy to share the accessors."""
        index_type = "unsignedShort" if len(mesh["positions"]) < 65536 else "unsignedInt"
        attributes = {
            "POSITION": builder.accessor(mesh["positions"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
            "NORMAL": builder.accessor(mesh["normals"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
            "TEXCOORD_0": builder.accessor(mesh["uvs"], "float", "VEC2", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
        }
        indices = builder.accessor(mesh["indices"], index_type, "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER)
        return {"attributes": attributes, "indices": indices, "material": material}

    @staticmethod
    def add_mesh(builder: GltfBuilder, name: str, parts: list) -> int:
        """Adds a mesh of one primitive for each pair of a mesh and the index of its material."""
        return builder.add("meshes", {"name": name, "primitives": [ModelFiles.primitive(builder, mesh, material) for mesh, material in parts]})

    @staticmethod
    def material(builder: GltfBuilder, name: str, color: str, roughness: float, metallic: float = 0.0, **extra: object) -> int:
        """Adds a material of a color of sRGB, with an optional `texture`, `emissive` color of sRGB and `strength` of its glow."""
        pbr = {"baseColorFactor": [*ModelFiles.linear(color), 1.0], "metallicFactor": metallic, "roughnessFactor": roughness}
        if "texture" in extra:
            pbr["baseColorTexture"] = {"index": extra["texture"]}
        material = {"name": name, "pbrMetallicRoughness": pbr}
        if "emissive" in extra:
            material["emissiveFactor"] = ModelFiles.linear(str(extra["emissive"]))
        if "strength" in extra:
            material["extensions"] = {"KHR_materials_emissive_strength": {"emissiveStrength": extra["strength"]}}
            used = builder.document.setdefault("extensionsUsed", [])
            if "KHR_materials_emissive_strength" not in used:
                used.append("KHR_materials_emissive_strength")
        return builder.add("materials", material)

    @staticmethod
    def node(builder: GltfBuilder, name: str, **fields: object) -> int:
        return builder.add("nodes", {"name": name, **fields})

    @staticmethod
    def adopt(builder: GltfBuilder, parent: int, children: list) -> None:
        builder.document["nodes"][parent]["children"] = children

    @staticmethod
    def scene(builder: GltfBuilder, name: str, roots: list) -> None:
        builder.add("scenes", {"name": name, "nodes": roots})
        builder.document["scene"] = 0

    @staticmethod
    def axis_angle(axis: tuple, angle: float) -> list[float]:
        x, y, z = ModelFiles.normalize(axis)
        sine = math.sin(angle / 2)
        return [round(x * sine, 7), round(y * sine, 7), round(z * sine, 7), round(math.cos(angle / 2), 7)]

    @staticmethod
    def look_rotation(eye: tuple, target: tuple, up: tuple = (0, 1, 0)) -> list[float]:
        """Returns the rotation that turns the negative `z` axis of a node at `eye` toward `target`, as cameras and lights of glTF look."""
        back = ModelFiles.normalize(tuple(eye[axis] - target[axis] for axis in range(3)))
        right = ModelFiles.normalize(ModelFiles.cross(up, back))
        upward = ModelFiles.cross(back, right)
        m00, m11, m22 = right[0], upward[1], back[2]
        trace = m00 + m11 + m22
        if trace > 0:
            s = math.sqrt(trace + 1) * 2
            quaternion = ((upward[2] - back[1]) / s, (back[0] - right[2]) / s, (right[1] - upward[0]) / s, s / 4)
        elif m00 > m11 and m00 > m22:
            s = math.sqrt(1 + m00 - m11 - m22) * 2
            quaternion = (s / 4, (upward[0] + right[1]) / s, (back[0] + right[2]) / s, (upward[2] - back[1]) / s)
        elif m11 > m22:
            s = math.sqrt(1 + m11 - m00 - m22) * 2
            quaternion = ((upward[0] + right[1]) / s, s / 4, (back[1] + upward[2]) / s, (back[0] - right[2]) / s)
        else:
            s = math.sqrt(1 + m22 - m00 - m11) * 2
            quaternion = ((back[0] + right[2]) / s, (back[1] + upward[2]) / s, s / 4, (right[1] - upward[0]) / s)
        return [round(value, 7) for value in ModelFiles.normalize(quaternion)]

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
    def cottage(builder: GltfBuilder, roof_uri: str | None) -> None:
        """Builds the cottage on its patch of grass, with the roof texture in the buffer, or in the file that `roof_uri` names."""
        builder.document["asset"]["copyright"] = "Made for the tests of Haylen."
        image = builder.image(ModelFiles.roof_tiles(), "image/png") if roof_uri is None else builder.add("images", {"name": "Roof tiles", "uri": roof_uri})
        sampler = builder.add("samplers", {"magFilter": ModelFiles.LINEAR, "minFilter": ModelFiles.LINEAR_MIPMAP_LINEAR, "wrapS": ModelFiles.REPEAT, "wrapT": ModelFiles.REPEAT})
        tiles = builder.add("textures", {"name": "Roof tiles", "sampler": sampler, "source": image})
        grass = ModelFiles.material(builder, "Grass", "#7CC56B", 1.0)
        walls = ModelFiles.material(builder, "Walls", "#F6E7C8", 0.85)
        roof = ModelFiles.material(builder, "Roof", "#FFFFFF", 0.7, texture=tiles)
        wood = ModelFiles.material(builder, "Wood", "#8A5A3B", 0.8)
        glass = ModelFiles.material(builder, "Window", "#9ED8FF", 0.15, emissive="#3C5A70")
        stone = ModelFiles.material(builder, "Stone", "#9C8F88", 0.9)
        leaves = ModelFiles.material(builder, "Leaves", "#5CB85C", 0.9)

        parts = [
            ("Ground", ModelFiles.cylinder(1.35, 0.1, 32), grass, (0, 0, 0)),
            ("Walls", ModelFiles.place(ModelFiles.box((1.6, 1.0, 1.3)), (0, 0.5, 0)), walls, (0, 0.1, 0)),
            ("Roof", ModelFiles.prism(1.9, 0.75, 1.6, 0.5), roof, (0, 1.1, 0)),
            ("Door", ModelFiles.place(ModelFiles.box((0.38, 0.6, 0.06)), (0, 0.3, 0)), wood, (0, 0.1, 0.66)),
            ("Window Left", ModelFiles.box((0.3, 0.3, 0.05)), glass, (-0.5, 0.75, 0.66)),
            ("Window Right", ModelFiles.box((0.3, 0.3, 0.05)), glass, (0.5, 0.75, 0.66)),
            ("Chimney", ModelFiles.place(ModelFiles.box((0.22, 0.6, 0.22)), (0, 0.3, 0)), stone, (0.5, 1.3, -0.3)),
            ("Bush Left", ModelFiles.sphere(0.28, 10, 16), leaves, (-0.95, 0.32, 0.6)),
            ("Bush Right", ModelFiles.sphere(0.2, 10, 16), leaves, (0.98, 0.26, 0.55)),
        ]
        children = []
        for name, mesh, material, place in parts:
            children.append(ModelFiles.node(builder, name, mesh=ModelFiles.add_mesh(builder, name, [(mesh, material)]), translation=list(place)))
        root = ModelFiles.node(builder, "Cottage")
        ModelFiles.adopt(builder, root, children)
        ModelFiles.scene(builder, "Cottage", [root])

    @staticmethod
    def cottage_files(files: dict) -> None:
        """Adds the cottage as one GLB file and as a `.gltf` file with its buffer and its roof texture in files beside it."""
        builder = GltfBuilder()
        ModelFiles.cottage(builder, None)
        files["cottage.glb"] = builder.glb()
        builder = GltfBuilder()
        ModelFiles.cottage(builder, "roof-tiles.png")
        text, binary = builder.separate("cottage.bin")
        files["cottage/cottage.gltf"] = text
        files["cottage/cottage.bin"] = binary
        files["cottage/roof-tiles.png"] = ModelFiles.roof_tiles()

    @staticmethod
    def materials_file(files: dict) -> None:
        """Adds a grid of 5 by 5 spheres on a stand, rough to the right of each row and more metal in each row further back, from a red plastic to gold."""
        builder = GltfBuilder()
        stand = ModelFiles.material(builder, "Stand", "#3B4152", 0.8)
        # Every sphere shares the accessors of the first, and only its material differs.
        shared = ModelFiles.primitive(builder, ModelFiles.sphere(0.3, 16, 24), stand)
        colors = ["#E0533F", "#E8743B", "#EE9A3A", "#F2B93F", "#F6CF56"]
        children = [ModelFiles.node(builder, "Stand", mesh=ModelFiles.add_mesh(builder, "Stand", [(ModelFiles.box((4.2, 0.2, 4.2)), stand)]), translation=[0, 0.1, 0])]
        for row in range(5):
            metallic = row / 4
            for column in range(5):
                roughness = round(0.05 + column / 4 * 0.95, 4)
                name = f"Metal {metallic:.2f} rough {roughness:.2f}"
                material = ModelFiles.material(builder, name, colors[row], roughness, metallic)
                mesh = builder.add("meshes", {"name": name, "primitives": [{**shared, "material": material}]})
                children.append(ModelFiles.node(builder, name, mesh=mesh, translation=[(column - 2) * 0.8, 0.5, (2 - row) * 0.8]))
        root = ModelFiles.node(builder, "Materials")
        ModelFiles.adopt(builder, root, children)
        ModelFiles.scene(builder, "Materials", [root])
        files["materials.glb"] = builder.glb()

    @staticmethod
    def textures_file(files: dict) -> None:
        """Adds five blocks in a row: the flower tile under the filter nearest, under the filter linear with mipmaps, repeated three times, mirrored three times, and a smiling sun of the extension `EXT_texture_webp` with a gray PNG fallback."""
        builder = GltfBuilder()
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
        plinth = ModelFiles.material(builder, "Plinth", "#3B4152", 0.8)
        children = []
        for index, (name, texture, tile) in enumerate(blocks):
            texture_index = builder.add("textures", {"name": name, **texture})
            material = ModelFiles.material(builder, name, "#FFFFFF", 0.7, texture=texture_index)
            parts = [(ModelFiles.place(ModelFiles.box((0.8, 0.8, 0.8), tile), (0, 0.6, 0)), material), (ModelFiles.place(ModelFiles.box((0.9, 0.2, 0.9)), (0, 0.1, 0)), plinth)]
            children.append(ModelFiles.node(builder, name, mesh=ModelFiles.add_mesh(builder, name, parts), translation=[(index - 2) * 1.15, 0, 0]))
        root = ModelFiles.node(builder, "Textures")
        ModelFiles.adopt(builder, root, children)
        ModelFiles.scene(builder, "Textures", [root])
        files["textures.glb"] = builder.glb()

    @staticmethod
    def tree(builder: GltfBuilder, name: str, place: tuple, height: float, bark: int, leaves: int) -> int:
        trunk = ModelFiles.cylinder(0.09, height * 0.35, 10)
        crown = ModelFiles.merge(ModelFiles.place(ModelFiles.cone(0.45, height * 0.55, 12), (0, height * 0.3, 0)), ModelFiles.place(ModelFiles.cone(0.33, height * 0.45, 12), (0, height * 0.55, 0)))
        mesh = ModelFiles.add_mesh(builder, name, [(trunk, bark), (crown, leaves)])
        return ModelFiles.node(builder, name, mesh=mesh, translation=list(place))

    @staticmethod
    def campsite_file(files: dict) -> None:
        """Adds a campsite at dusk with a tent, a campfire, trees and a lantern, three cameras of both projections and the lights of the extension `KHR_lights_punctual`: the fire, the lantern and the moon."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_lights_punctual"]
        builder.document["extensions"] = {
            "KHR_lights_punctual": {
                "lights": [
                    {"name": "Fire", "type": "point", "color": ModelFiles.linear("#FF9A48"), "intensity": 14, "range": 5},
                    {"name": "Lantern", "type": "spot", "color": ModelFiles.linear("#FFE7A8"), "intensity": 40, "range": 7, "spot": {"innerConeAngle": 0.25, "outerConeAngle": 0.5}},
                    {"name": "Moon", "type": "directional", "color": ModelFiles.linear("#9DB4FF"), "intensity": 0.8},
                ]
            }
        }
        grass = ModelFiles.material(builder, "Grass", "#5E9E57", 1.0)
        canvas = ModelFiles.material(builder, "Tent", "#F0874A", 0.85)
        wood = ModelFiles.material(builder, "Wood", "#7A4E33", 0.9)
        stone = ModelFiles.material(builder, "Stone", "#9A9AA2", 0.9)
        flame = ModelFiles.material(builder, "Flame", "#FFB347", 0.9, emissive="#FF8A2E", strength=6)
        glow = ModelFiles.material(builder, "Lamp", "#FFE7A8", 0.5, emissive="#FFE7A8", strength=4)
        leaves = ModelFiles.material(builder, "Pine", "#3F8F58", 0.9)
        metal = ModelFiles.material(builder, "Metal", "#4A4E5A", 0.4, 1.0)

        stones = [ModelFiles.place(ModelFiles.sphere(0.09, 6, 10), (0.32 * math.cos(angle), 0.05, 0.32 * math.sin(angle)), (1, 0.7, 1)) for angle in (index * math.pi / 4 for index in range(8))]
        logs = ModelFiles.merge(ModelFiles.place(ModelFiles.box((0.5, 0.09, 0.09)), (0, 0.05, 0), yaw=0.5), ModelFiles.place(ModelFiles.box((0.5, 0.09, 0.09)), (0, 0.1, 0), yaw=-0.6))
        fire_mesh = ModelFiles.add_mesh(builder, "Campfire", [(ModelFiles.merge(*stones), stone), (logs, wood), (ModelFiles.place(ModelFiles.cone(0.16, 0.42, 10), (0, 0.1, 0)), flame)])
        lantern_mesh = ModelFiles.add_mesh(builder, "Lantern", [(ModelFiles.cylinder(0.04, 1.5, 8), metal), (ModelFiles.place(ModelFiles.box((0.18, 0.24, 0.18)), (0, 1.62, 0)), glow)])
        children = [
            ModelFiles.node(builder, "Ground", mesh=ModelFiles.add_mesh(builder, "Ground", [(ModelFiles.cylinder(2.8, 0.1, 40), grass)]), translation=[0, -0.1, 0]),
            ModelFiles.node(
                builder, "Tent", mesh=ModelFiles.add_mesh(builder, "Tent", [(ModelFiles.prism(1.4, 1.0, 1.3), canvas)]), translation=[-0.9, 0, -0.5], rotation=ModelFiles.axis_angle((0, 1, 0), 1.2)
            ),
            ModelFiles.node(builder, "Campfire", mesh=fire_mesh, translation=[0.5, 0, 0.5]),
            ModelFiles.node(builder, "Lantern", mesh=lantern_mesh, translation=[1.5, 0, -0.9]),
            ModelFiles.tree(builder, "Pine Left", (-2.0, 0, 0.7), 2.2, wood, leaves),
            ModelFiles.tree(builder, "Pine Back", (0.3, 0, -1.9), 2.6, wood, leaves),
            ModelFiles.tree(builder, "Pine Right", (2.0, 0, 0.9), 1.8, wood, leaves),
        ]
        fire_light = ModelFiles.node(builder, "Fire Light", translation=[0.5, 0.45, 0.5], extensions={"KHR_lights_punctual": {"light": 0}})
        lantern_light = ModelFiles.node(
            builder, "Lantern Light", translation=[1.5, 1.55, -0.9], rotation=ModelFiles.look_rotation((1.5, 1.55, -0.9), (-0.6, 0, -0.3)), extensions={"KHR_lights_punctual": {"light": 1}}
        )
        moon = ModelFiles.node(builder, "Moon", rotation=ModelFiles.look_rotation((2, 4, 3), (0, 0, 0)), extensions={"KHR_lights_punctual": {"light": 2}})
        builder.add("cameras", {"name": "Overview", "type": "perspective", "perspective": {"yfov": 0.85, "znear": 0.1, "zfar": 60, "aspectRatio": 1.78}})
        builder.add("cameras", {"name": "By the fire", "type": "perspective", "perspective": {"yfov": 0.6, "znear": 0.05}})
        builder.add("cameras", {"name": "Map", "type": "orthographic", "orthographic": {"xmag": 3.2, "ymag": 3.2, "znear": 0.1, "zfar": 20}})
        overview = ModelFiles.node(builder, "Overview Camera", camera=0, translation=[4.2, 3.0, 4.6], rotation=ModelFiles.look_rotation((4.2, 3.0, 4.6), (0, 0.4, 0)))
        close = ModelFiles.node(builder, "Fire Camera", camera=1, translation=[1.4, 0.7, 1.9], rotation=ModelFiles.look_rotation((1.4, 0.7, 1.9), (-0.4, 0.4, -0.3)))
        top = ModelFiles.node(builder, "Map Camera", camera=2, translation=[0, 8, 0], rotation=ModelFiles.look_rotation((0, 8, 0), (0, 0, 0), (0, 0, -1)))
        root = ModelFiles.node(builder, "Campsite")
        ModelFiles.adopt(builder, root, [*children, fire_light, lantern_light, moon, overview, close, top])
        ModelFiles.scene(builder, "Campsite", [root])
        files["campsite.glb"] = builder.glb()

    @staticmethod
    def crane_file(files: dict) -> None:
        """Adds a crane whose parts hang from each other: the base, the turret that turns on it, the boom that rises from the turret, the arm at the end of the boom and the hook at the end of the arm, each node placed at the joint it turns around."""
        builder = GltfBuilder()
        paint = ModelFiles.material(builder, "Crane", "#F2B93F", 0.55)
        dark = ModelFiles.material(builder, "Steel", "#3B4152", 0.5, 0.6)
        cab = ModelFiles.material(builder, "Cab", "#E0533F", 0.5)
        window = ModelFiles.material(builder, "Cab Window", "#9ED8FF", 0.1)
        hook = ModelFiles.material(builder, "Hook", "#E0533F", 0.35, 0.8)
        base = ModelFiles.add_mesh(builder, "Base", [(ModelFiles.place(ModelFiles.box((1.4, 0.3, 1.4)), (0, 0.15, 0)), dark)])
        turret = ModelFiles.add_mesh(
            builder,
            "Turret",
            [
                (ModelFiles.cylinder(0.5, 0.25, 24), paint),
                (ModelFiles.place(ModelFiles.box((0.6, 0.55, 0.6)), (-0.1, 0.52, 0)), cab),
                (ModelFiles.place(ModelFiles.box((0.05, 0.25, 0.4)), (0.21, 0.6, 0)), window),
            ],
        )
        boom = ModelFiles.add_mesh(builder, "Boom", [(ModelFiles.place(ModelFiles.box((1.8, 0.18, 0.22)), (0.9, 0, 0)), paint)])
        arm = ModelFiles.add_mesh(builder, "Arm", [(ModelFiles.place(ModelFiles.box((1.1, 0.14, 0.18)), (0.55, 0, 0)), paint)])
        hook_mesh = ModelFiles.add_mesh(
            builder, "Hook", [(ModelFiles.place(ModelFiles.box((0.03, 0.6, 0.03)), (0, -0.3, 0)), dark), (ModelFiles.place(ModelFiles.sphere(0.1, 8, 12), (0, -0.66, 0)), hook)]
        )
        hook_node = ModelFiles.node(builder, "Hook", mesh=hook_mesh, translation=[1.1, 0, 0])
        arm_node = ModelFiles.node(builder, "Arm", mesh=arm, translation=[1.8, 0, 0], rotation=ModelFiles.axis_angle((0, 0, 1), -0.6), children=[hook_node])
        boom_node = ModelFiles.node(builder, "Boom", mesh=boom, translation=[0.15, 0.6, 0], rotation=ModelFiles.axis_angle((0, 0, 1), 0.5), children=[arm_node])
        turret_node = ModelFiles.node(builder, "Turret", mesh=turret, translation=[0, 0.3, 0], children=[boom_node])
        base_node = ModelFiles.node(builder, "Base", mesh=base, children=[turret_node])
        ModelFiles.scene(builder, "Crane", [base_node])
        files["crane.glb"] = builder.glb()

    @staticmethod
    def animation(builder: GltfBuilder, name: str, channels: list) -> None:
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
        builder = GltfBuilder()
        grass = ModelFiles.material(builder, "Grass", "#7CC56B", 1.0)
        walls = ModelFiles.material(builder, "Walls", "#F6E7C8", 0.85)
        roof = ModelFiles.material(builder, "Cap", "#8A5A3B", 0.75)
        sail = ModelFiles.material(builder, "Sails", "#FFFFFF", 0.8)
        wood = ModelFiles.material(builder, "Wood", "#6B4630", 0.8)
        flag = ModelFiles.material(builder, "Flag", "#E0533F", 0.7)
        wool = ModelFiles.material(builder, "Wool", "#FAF7F0", 1.0)
        face = ModelFiles.material(builder, "Face", "#3B3340", 0.7)

        ground = ModelFiles.node(builder, "Ground", mesh=ModelFiles.add_mesh(builder, "Ground", [(ModelFiles.cylinder(2.6, 0.1, 40), grass)]), translation=[0, -0.1, 0])
        tower = ModelFiles.add_mesh(builder, "Tower", [(ModelFiles.cylinder(0.75, 2.0, 8, 0.5), walls), (ModelFiles.place(ModelFiles.box((0.4, 0.6, 0.06)), (0, 0.3, 0.7)), wood)])
        cap = ModelFiles.add_mesh(builder, "Cap", [(ModelFiles.cone(0.7, 0.8, 8), roof)])
        blade = ModelFiles.place(ModelFiles.box((0.26, 1.2, 0.04)), (0, 0.72, 0))
        sails = [ModelFiles.roll(blade, quarter * math.pi / 2) for quarter in range(4)]
        hub = ModelFiles.add_mesh(builder, "Sails", [(ModelFiles.merge(*sails), sail), (ModelFiles.sphere(0.13, 8, 12), wood)])
        pole = ModelFiles.add_mesh(builder, "Flag", [(ModelFiles.cylinder(0.02, 0.5, 6), wood), (ModelFiles.place(ModelFiles.box((0.3, 0.18, 0.02)), (0.15, 0.4, 0)), flag)])
        body = ModelFiles.merge(
            ModelFiles.place(ModelFiles.sphere(0.32, 10, 16), (0, 0.42, 0), (1.25, 0.95, 1)),
            *[ModelFiles.place(ModelFiles.cylinder(0.05, 0.2, 8), (x, 0.0, z)) for x in (-0.2, 0.2) for z in (-0.13, 0.13)],
        )
        head = ModelFiles.place(ModelFiles.box((0.22, 0.24, 0.24)), (0.45, 0.55, 0))
        sheep_mesh = ModelFiles.add_mesh(builder, "Sheep", [(body, wool), (head, face)])

        hub_node = ModelFiles.node(builder, "Sails", mesh=hub, translation=[0, 0.25, 0.72])
        flag_node = ModelFiles.node(builder, "Flag", mesh=pole, translation=[0, 0.75, 0])
        cap_node = ModelFiles.node(builder, "Cap", mesh=cap, translation=[0, 2.0, 0], children=[hub_node, flag_node])
        tower_node = ModelFiles.node(builder, "Tower", mesh=tower, children=[cap_node])
        sheep_node = ModelFiles.node(builder, "Sheep", mesh=sheep_mesh, translation=[1.5, 0, 0.9], rotation=ModelFiles.axis_angle((0, 1, 0), -0.6))
        root = ModelFiles.node(builder, "Windmill")
        ModelFiles.adopt(builder, root, [ground, tower_node, sheep_node])
        ModelFiles.scene(builder, "Windmill", [root])

        spin = [ModelFiles.axis_angle((0, 0, 1), -step * math.pi / 2) for step in range(5)]
        ModelFiles.animation(builder, "Spin", [(hub_node, "rotation", "LINEAR", [0.0, 1.0, 2.0, 3.0, 4.0], spin)])
        sway = [ModelFiles.axis_angle((0, 1, 0), angle) for angle in (0.0, 0.5, 0.0, -0.5, 0.0)]
        ModelFiles.animation(builder, "Sway", [(cap_node, "rotation", "LINEAR", [0.0, 1.5, 3.0, 4.5, 6.0], sway)])
        start, top, end = (1.5, 0.0, 0.9), (0.9, 0.7, 1.3), (0.3, 0.0, 1.7)
        # Each key of a cubic spline holds the tangent that reaches it, its value and the tangent that leaves it, so the sheep leaves the ground fast, rests a moment at the top and lands fast.
        hop_values = [(0.0, 0.0, 0.0), start, (-1.2, 2.8, 0.8), (-1.2, 0.0, 0.8), top, (-1.2, 0.0, 0.8), (-1.2, -2.8, 0.8), end, (0.0, 0.0, 0.0)]
        squash = [(1.0, 1.0, 1.0), (1.0, 1.0, 1.0), (1.15, 0.75, 1.15), (1.0, 1.0, 1.0)]
        ModelFiles.animation(builder, "Hop", [(sheep_node, "translation", "CUBICSPLINE", [0.0, 0.5, 1.0], hop_values), (sheep_node, "scale", "LINEAR", [0.0, 0.85, 1.0, 1.2], squash)])
        flip = [ModelFiles.axis_angle((0, 1, 0), angle) for angle in (0.0, math.pi / 2, math.pi, math.pi * 1.5)]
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
        if operation in ModelFiles.BEHAVIOR_OUTPUTS:
            declaration["extension"] = "KHR_node_selectability" if operation == "event/onSelect" else "KHR_node_hoverability"
            declaration["outputValueSockets"] = {name: ModelFiles.behavior_value(kind) for name, kind in ModelFiles.BEHAVIOR_OUTPUTS[operation].items()}
        if declaration not in graph["declarations"]:
            graph["declarations"].append(declaration)
        node: dict = {"declaration": graph["declarations"].index(declaration)}
        if configuration:
            node["configuration"] = {name: {"value": value if isinstance(value, list) else [value]} for name, value in configuration.items()}
        for name, value in values.items():
            source = {"node": value} if isinstance(value, int) else {"node": value[0], "socket": value[1]} if isinstance(value, tuple) else value
            # The sockets that the extension names by numbers take an underscore in front, since a keyword starts with no digit.
            node.setdefault("values", {})[name.lstrip("_")] = source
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
        """Returns the behavior graph of the signal cottage. A press on the door swings it on its hinge and reports it once it stops, a press on the lamp or the event `lamp:set` lights it, a pointer over the door brightens its paint, and the vane turns at the speed of the variable `wind`."""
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
        store = node(graph, "variable/set", {"variables": [is_open]}, _0=node(graph, "math/not", a=opened))
        hinge = node(graph, "math/select", condition=opened, a=value("float4", *ModelFiles.axis_angle((0, 1, 0), -1.9)), b=value("float4", 0, 0, 0, 1))
        eased = {"p1": value("float2", 0.35, 0), "p2": value("float2", 0.25, 1)}
        swing = node(graph, "pointer/interpolate", {"pointer": f"/nodes/{door}/rotation", "type": kind("float4")}, value=hinge, duration=value("float", 0.7), **eased)
        report = node(graph, "event/send", {"event": door_moved}, open=opened)
        ModelFiles.behavior_flow(graph, press, store, swing)
        ModelFiles.behavior_flow(graph, swing, report, socket="done")

        # The press turns the lamp over and the event of the app sets it, and both go on to the glow of the glass and the light around it.
        touch = node(graph, "event/onSelect", {"nodeIndex": lamp})
        order = node(graph, "event/receive", {"event": lamp_set})
        lit = node(graph, "variable/get", {"variable": is_lit})
        flip = node(graph, "variable/set", {"variables": [is_lit]}, _0=node(graph, "math/not", a=lit))
        obey = node(graph, "variable/set", {"variables": [is_lit]}, _0=(order, "on"))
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
                value=value("float4", *ModelFiles.linear(color), 1),
            )
            note = node(graph, "event/send", {"event": door_hover}, over=value("bool", over))
            ModelFiles.behavior_flow(graph, pointer, tint, note)

        # The first tick has no tick before it and gives no number, so it adds no time.
        tick = node(graph, "event/onTick")
        first = node(graph, "math/isNaN", a=(tick, "timeSinceLastTick"))
        passed = node(graph, "math/select", condition=first, a=value("float", 0), b=(tick, "timeSinceLastTick"))
        step = node(graph, "math/mul", a=node(graph, "variable/get", {"variable": wind}), b=passed)
        turned = node(graph, "variable/get", {"variable": angle})
        keep = node(graph, "variable/set", {"variables": [angle]}, _0=node(graph, "math/add", a=turned, b=step))
        around = node(graph, "math/quatFromAxisAngle", axis=value("float3", 0, 1, 0), angle=turned)
        spin = node(graph, "pointer/set", {"pointer": f"/nodes/{vane}/rotation", "type": kind("float4")}, value=around)
        ModelFiles.behavior_flow(graph, tick, keep, spin)
        return graph

    @staticmethod
    def signal_cottage_file(files: dict) -> None:
        """Adds the signal cottage, whose door hangs on its hinge in front of a warm room, with a lamp on a post beside it and a weather vane on its roof, which the behavior graph of the file moves and lights."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_interactivity", "KHR_lights_punctual", "KHR_node_hoverability", "KHR_node_selectability"]
        grass = ModelFiles.material(builder, "Grass", "#7CC56B", 1.0)
        walls = ModelFiles.material(builder, "Walls", "#F6E7C8", 0.85)
        roof = ModelFiles.material(builder, "Roof", "#4F7FA8", 0.7)
        paint = ModelFiles.material(builder, "Door Paint", "#C7502F", 0.6)
        room = ModelFiles.material(builder, "Room", "#FFC873", 0.9, emissive="#FFB347", strength=1.5)
        brass = ModelFiles.material(builder, "Brass", "#D9A441", 0.35, 0.9)
        iron = ModelFiles.material(builder, "Iron", "#3B4152", 0.5, 0.6)
        glow = ModelFiles.material(builder, "Lamp Glass", "#FFF1CC", 0.4, emissive="#FFD27A", strength=0)
        glass = ModelFiles.material(builder, "Window", "#9ED8FF", 0.15, emissive="#3C5A70")
        stone = ModelFiles.material(builder, "Stone", "#9C8F88", 0.9)
        leaves = ModelFiles.material(builder, "Leaves", "#5CB85C", 0.9)

        house = [
            (ModelFiles.cylinder(1.35, 0.1, 40), grass),
            (ModelFiles.place(ModelFiles.box((1.6, 1.0, 1.3)), (0, 0.6, 0)), walls),
            (ModelFiles.place(ModelFiles.prism(1.9, 0.75, 1.6), (0, 1.1, 0)), roof),
            (ModelFiles.place(ModelFiles.box((0.34, 0.52, 0.02)), (0, 0.43, 0.65)), room),
            (ModelFiles.merge(*[ModelFiles.place(ModelFiles.box((0.3, 0.3, 0.05)), (x, 0.75, 0.66)) for x in (-0.52, 0.52)]), glass),
            (ModelFiles.merge(ModelFiles.place(ModelFiles.box((0.22, 0.6, 0.22)), (0.5, 1.6, -0.3)), ModelFiles.place(ModelFiles.box((0.5, 0.06, 0.26)), (0, 0.13, 0.82))), stone),
            (ModelFiles.place(ModelFiles.sphere(0.24, 10, 16), (-0.9, 0.28, 0.66)), leaves),
        ]
        leaf = ModelFiles.place(ModelFiles.box((0.38, 0.56, 0.06)), (0.19, 0.28, 0))
        knob = ModelFiles.place(ModelFiles.sphere(0.03, 8, 12), (0.32, 0.3, 0.05))
        post = ModelFiles.merge(ModelFiles.cylinder(0.09, 0.05, 16), ModelFiles.cylinder(0.03, 0.8, 12), ModelFiles.place(ModelFiles.cone(0.13, 0.12, 16), (0, 0.99, 0)))
        lantern = ModelFiles.place(ModelFiles.cylinder(0.08, 0.2, 16, 0.1), (0, 0.8, 0))
        arrow = ModelFiles.merge(
            ModelFiles.place(ModelFiles.box((0.42, 0.025, 0.025)), (0, 0.3, 0)),
            ModelFiles.place(ModelFiles.box((0.12, 0.13, 0.02)), (-0.2, 0.3, 0)),
            ModelFiles.place(ModelFiles.roll(ModelFiles.cone(0.06, 0.14, 12), -math.pi / 2), (0.2, 0.3, 0)),
        )
        children = [
            ModelFiles.node(builder, "House", mesh=ModelFiles.add_mesh(builder, "House", house)),
            ModelFiles.node(builder, "Door", mesh=ModelFiles.add_mesh(builder, "Door", [(leaf, paint), (knob, brass)]), translation=[-0.19, 0.165, 0.69]),
            ModelFiles.node(builder, "Lamp", mesh=ModelFiles.add_mesh(builder, "Lamp", [(post, iron), (lantern, glow)]), translation=[0.92, 0.1, 0.68]),
            ModelFiles.node(builder, "Vane", mesh=ModelFiles.add_mesh(builder, "Vane", [(ModelFiles.cylinder(0.015, 0.36, 8), iron), (arrow, brass)]), translation=[-0.45, 1.84, 0]),
            ModelFiles.node(builder, "Lamp Light", translation=[0.92, 1.0, 0.68], extensions={"KHR_lights_punctual": {"light": 0}}),
        ]
        builder.document["extensions"] = {
            "KHR_lights_punctual": {"lights": [{"name": "Lamp", "type": "point", "color": ModelFiles.linear("#FFD27A"), "intensity": 0, "range": 4}]},
            "KHR_interactivity": {"graphs": [ModelFiles.signal_graph(children[1], children[2], children[3], paint, glow)], "graph": 0},
        }
        root = ModelFiles.node(builder, "Signal Cottage")
        ModelFiles.adopt(builder, root, children)
        ModelFiles.scene(builder, "Signal Cottage", [root])
        files["signal-cottage.glb"] = builder.glb()

    @staticmethod
    def screens_file(files: dict) -> None:
        """Adds two screens that play the clip of the video tests, `video/clip.mp4`, which stays in its own file: a television whose video plays by itself over and over, and a crank theater whose animation `Crank` turns the crank twice and moves the playhead of its video through the clip, over six seconds."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_animation_pointer", "KHR_texture_video"]
        builder.document["extensions"] = {"KHR_texture_video": {"videos": [{"name": "Clip", "uri": "../video/clip.mp4", "mimeType": "video/mp4"}]}}
        card = builder.image(ModelFiles.test_card(), "image/png")
        sampler = builder.add("samplers", {"magFilter": ModelFiles.LINEAR, "minFilter": ModelFiles.LINEAR_MIPMAP_LINEAR, "wrapS": ModelFiles.CLAMP, "wrapT": ModelFiles.CLAMP})
        played = builder.add("textures", {"name": "Television Picture", "sampler": sampler, "source": card, "extensions": {"KHR_texture_video": {"source": 0, "autoplay": True, "loop": True}}})
        cranked = builder.add("textures", {"name": "Theater Picture", "sampler": sampler, "source": card, "extensions": {"KHR_texture_video": {"source": 0, "loop": True}}})

        coral = ModelFiles.material(builder, "Coral", "#E8674A", 0.45)
        teal = ModelFiles.material(builder, "Teal", "#2F8F8A", 0.5)
        cream = ModelFiles.material(builder, "Cream", "#F6E7C8", 0.6)
        dark = ModelFiles.material(builder, "Bezel", "#23263A", 0.35)
        wood = ModelFiles.material(builder, "Wood", "#8A5A3B", 0.75)
        brass = ModelFiles.material(builder, "Brass", "#D9A441", 0.35, 0.9)
        glow = ModelFiles.material(builder, "Television Screen", "#101018", 0.3, emissive="#FFFFFF", strength=2.6)
        builder.document["materials"][glow]["emissiveTexture"] = {"index": played}
        film = ModelFiles.material(builder, "Theater Screen", "#FFFFFF", 0.7, texture=cranked)

        picture = ModelFiles.place(ModelFiles.picture_plane(1.12, 0.63), (0, 0.07, 0.337))
        bezel = ModelFiles.place(ModelFiles.rounded_box((1.24, 0.75, 0.08), 0.035), (0, 0.07, 0.29))
        cabinet = ModelFiles.rounded_box((1.44, 1.06, 0.6), 0.09, 6)
        knobs = [ModelFiles.place(ModelFiles.roll(ModelFiles.cylinder(0.05, 0.05, 20, 0.042), -math.pi / 2), (x, -0.41, 0.295), yaw=-math.pi / 2) for x in (0.4, 0.55)]
        slats = [ModelFiles.place(ModelFiles.rounded_box((0.62, 0.02, 0.02), 0.009, 2), (-0.25, y, 0.3)) for y in (-0.44, -0.41, -0.38)]
        legs = [ModelFiles.place(ModelFiles.roll(ModelFiles.cylinder(0.025, 0.4, 12, 0.045), side * 0.16), (side * 0.6, -0.88, z)) for side in (-1, 1) for z in (-0.18, 0.18)]
        rods = [ModelFiles.place(ModelFiles.roll(ModelFiles.cylinder(0.012, 0.48, 10), -side * 0.5), (side * 0.03, 0.5, -0.05)) for side in (-1, 1)]
        tips = [ModelFiles.place(ModelFiles.sphere(0.035, 10, 14), (side * (0.03 + 0.48 * math.sin(0.5)), 0.5 + 0.48 * math.cos(0.5), -0.05)) for side in (-1, 1)]
        television = [
            (cabinet, coral),
            (bezel, dark),
            (picture, glow),
            (ModelFiles.merge(*knobs, *slats, ModelFiles.place(ModelFiles.rounded_box((0.26, 0.06, 0.18), 0.025), (0, 0.54, -0.05))), cream),
            (ModelFiles.merge(*legs), wood),
            (ModelFiles.merge(*rods, *tips), brass),
        ]
        theater = [
            (cabinet, teal),
            (bezel, brass),
            (picture, film),
            (ModelFiles.merge(ModelFiles.place(ModelFiles.rounded_box((1.2, 0.3, 0.5), 0.04), (0, -0.67, 0)), ModelFiles.place(ModelFiles.rounded_box((1.4, 0.08, 0.62), 0.03), (0, -0.84, 0))), wood),
            (ModelFiles.merge(*slats, ModelFiles.place(ModelFiles.rounded_box((1.5, 0.09, 0.66), 0.04), (0, 0.54, 0))), cream),
        ]
        wheel = ModelFiles.merge(
            ModelFiles.roll(ModelFiles.cylinder(0.26, 0.05, 40), -math.pi / 2), ModelFiles.place(ModelFiles.roll(ModelFiles.cylinder(0.025, 0.16, 14), -math.pi / 2), (0.04, 0.18, 0))
        )
        crank = [(wheel, brass), (ModelFiles.place(ModelFiles.sphere(0.05, 12, 16), (0.22, 0.18, 0)), coral)]

        handle = ModelFiles.node(builder, "Crank", mesh=ModelFiles.add_mesh(builder, "Crank", crank), translation=[0.72, 0, 0])
        children = [
            ModelFiles.node(builder, "Television", mesh=ModelFiles.add_mesh(builder, "Television", television), translation=[-0.95, 0.884, 0]),
            ModelFiles.node(builder, "Theater", mesh=ModelFiles.add_mesh(builder, "Theater", theater), translation=[0.85, 0.88, 0], children=[handle]),
        ]
        root = ModelFiles.node(builder, "Screens")
        ModelFiles.adopt(builder, root, children)
        ModelFiles.scene(builder, "Screens", [root])

        turns = [ModelFiles.axis_angle((1, 0, 0), step * math.pi / 2) for step in range(9)]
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
        node, linear = ModelFiles.texture_node, ModelFiles.linear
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
        node, linear = ModelFiles.texture_node, ModelFiles.linear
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
        node, linear = ModelFiles.texture_node, ModelFiles.linear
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
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_texture_procedurals_mx_1_39", "KHR_texture_procedurals"]
        graphs = [ModelFiles.marble_graph(), ModelFiles.terrazzo_graph(), ModelFiles.tile_graph()]
        builder.document["extensions"] = {"KHR_texture_procedurals": {"procedurals": graphs}}
        gray = Image.blank(1, 1)
        gray.pixels[:] = bytes((150, 150, 150, 255))
        fallback = builder.add("textures", {"name": "Fallback", "source": builder.image(gray.encode(6), "image/png")})

        # The materials of the pictures come first, in the order of the boards.
        paints = []
        for index, graph in enumerate(graphs):
            paints.append(ModelFiles.material(builder, graph["name"], "#FFFFFF", (0.25, 0.45, 0.2)[index], texture=fallback))
            texture = builder.document["materials"][paints[index]]["pbrMetallicRoughness"]["baseColorTexture"]
            texture["extensions"] = {"KHR_texture_procedurals": {"index": index, "output": "out"}}
        wood = ModelFiles.material(builder, "Wood", "#B07A45", 0.7)
        trims = [ModelFiles.material(builder, f"{name} Frame", color, 0.5) for name, color in (("Marble", "#F6E7C8"), ("Terrazzo", "#E8674A"), ("Tiles", "#2F8F8A"))]
        frame = ModelFiles.place(ModelFiles.rounded_box((1.24, 1.24, 0.12), 0.05, 3), (0, 0.74, 0))
        picture = ModelFiles.place(ModelFiles.picture_plane(1.08, 1.08), (0, 0.74, 0.0605))
        feet = ModelFiles.merge(*(ModelFiles.place(ModelFiles.rounded_box((0.14, 0.14, 0.44), 0.035, 2), (side * 0.42, 0.07, 0)) for side in (-1, 1)))
        children = []
        for index, graph in enumerate(graphs):
            mesh = ModelFiles.add_mesh(builder, graph["name"], [(frame, trims[index]), (picture, paints[index]), (feet, wood)])
            children.append(ModelFiles.node(builder, graph["name"], mesh=mesh, translation=[1.45 * (index - 1), 0, 0]))
        root = ModelFiles.node(builder, "Boards")
        ModelFiles.adopt(builder, root, children)
        ModelFiles.scene(builder, "Boards", [root])
        files["boards.glb"] = builder.glb()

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
        builder = GltfBuilder()
        material = ModelFiles.material(builder, "Block", "#8FB0FF", 0.6)
        mesh = ModelFiles.add_mesh(builder, "Block", [(ModelFiles.box((1, 1, 1)), material)])
        ModelFiles.node(builder, "Block", mesh=mesh)
        ModelFiles.scene(builder, "Block", [0])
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
