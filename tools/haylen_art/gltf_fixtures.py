"""Writes the glTF files that the tests of the reader of the engine read, in `engine/tests/data/gltf/content/`, and checks that the files there are the ones it writes.

The files are made for the project: a cube, a cylinder and an icosphere, a hierarchy with a mirrored node and instances of one mesh, a skinned character without and with a morph target, skins whose inverse bind matrices flatten an axis, a mesh with morph targets, a mesh whose morph targets share a name, cameras with a light, a grid of 7 by 7 materials, a cube with a base color, a metal and roughness and a normal texture, scaled nodes and a mesh of points for collision shapes, the bodies, colliders, triggers and joints of glTF physics, one file for each part of the core of glTF 2.0 and a texture of the extension of WebP images, a glass cube with the textures of transmission and volume, a glass cube that the alpha of its texture cuts, a sign cube with a texture of retroreflection, two cubes whose textures play videos, a scene whose sounds an audio graph and a node play, three cubes whose textures procedural graphs paint, a wall whose graph reads an image, a box with variants of its materials, boxes with the visibility, selectability, hoverability and XMP metadata of their nodes, each as a GLB file, a `.gltf` file with files beside it or a `.gltf` file with `data:` URIs, and the broken files under `invalid/` that the reader must refuse. Run it with `uv run python -m haylen_art.gltf_fixtures` to write them, and with `--check` to list the files that differ, which fails when one does.
"""

import base64
import json
import math
import struct
import sys

from haylen.core.repository import Repository
from haylen_art.gltf_builder import GltfBuilder
from haylen_art.jpeg_image import JpegImage
from haylen_art.png_image import Image
from haylen_art.vector_math import VectorMath


class GltfFixtures:
    """The glTF files of the tests of the reader, which `write` makes into a map from their paths to their bytes."""

    FOLDER = Repository.ENGINE / "tests" / "data" / "gltf" / "content"

    @staticmethod
    def checker(size: int, first: tuple, second: tuple) -> bytes:
        """Returns a PNG file of a checker of two colors in cells of a quarter of its side, stored without compression so its bytes never change."""
        image = Image.blank(size, size)
        cell = size // 4
        for y in range(size):
            for x in range(size):
                color = first if (x // cell + y // cell) % 2 == 0 else second
                image.pixels[(y * size + x) * 4 : (y * size + x) * 4 + 4] = bytes(color)
        return image.encode(0)

    @staticmethod
    def gray_checker() -> bytes:
        """Returns a JPEG file of 16 by 16 pixels in four blocks of 8 by 8, light and dark."""
        grays = bytes(192 if (x // 8 + y // 8) % 2 == 0 else 64 for y in range(16) for x in range(16))
        return JpegImage(16, 16, grays).encode()

    @staticmethod
    def color_grid() -> bytes:
        """Returns a PNG file of 64 by 64 pixels in a grid of 4 by 4 cells of distinct colors, so a test sees where each part of the texture lands."""
        colors = [
            (220, 60, 50),
            (240, 150, 40),
            (245, 215, 70),
            (120, 190, 70),
            (40, 150, 110),
            (50, 180, 200),
            (60, 110, 220),
            (110, 70, 200),
            (190, 70, 170),
            (240, 130, 160),
            (150, 100, 60),
            (240, 240, 240),
            (160, 160, 160),
            (80, 80, 80),
            (20, 20, 20),
            (200, 230, 120),
        ]
        image = Image.blank(64, 64)
        for y in range(64):
            for x in range(64):
                image.pixels[(y * 64 + x) * 4 : (y * 64 + x) * 4 + 4] = bytes((*colors[(y // 16) * 4 + x // 16], 255))
        return image.encode(0)

    @staticmethod
    def metal_roughness() -> bytes:
        """Returns a PNG file of 64 by 64 pixels whose green roughness grows in four bands from left to right and whose blue metalness grows in four bands from top to bottom, with red at one as glTF leaves it unused."""
        image = Image.blank(64, 64)
        for y in range(64):
            for x in range(64):
                roughness = 40 + (x // 16) * 70
                metalness = (y // 16) * 85
                image.pixels[(y * 64 + x) * 4 : (y * 64 + x) * 4 + 4] = bytes((255, roughness, metalness, 255))
        return image.encode(0)

    @staticmethod
    def bump_normals() -> bytes:
        """Returns a PNG file of 64 by 64 pixels of a normal map in tangent space with a dome in each cell of 16 by 16 pixels, with x to the right and y up in the image as glTF defines it, and flat between the domes."""
        image = Image.blank(64, 64)
        radius = 6.0
        for y in range(64):
            for x in range(64):
                offset_x = (x % 16 + 0.5 - 8) / radius
                offset_y = (y % 16 + 0.5 - 8) / radius
                distance = offset_x * offset_x + offset_y * offset_y
                normal = (offset_x, -offset_y, math.sqrt(1 - distance)) if distance < 1 else (0.0, 0.0, 1.0)
                encoded = tuple(round((component * 0.5 + 0.5) * 255) for component in normal)
                image.pixels[(y * 64 + x) * 4 : (y * 64 + x) * 4 + 4] = bytes((*encoded, 255))
        return image.encode(0)

    @staticmethod
    def cube() -> dict:
        """Returns a unit cube with four vertices on each face, with normals, tangents and texture coordinates, and its indices."""
        faces = [((1, 0, 0), (0, 0, -1)), ((-1, 0, 0), (0, 0, 1)), ((0, 1, 0), (1, 0, 0)), ((0, -1, 0), (1, 0, 0)), ((0, 0, 1), (1, 0, 0)), ((0, 0, -1), (-1, 0, 0))]
        mesh = {"positions": [], "normals": [], "tangents": [], "uvs": [], "indices": []}
        for normal, tangent in faces:
            bitangent = (normal[1] * tangent[2] - normal[2] * tangent[1], normal[2] * tangent[0] - normal[0] * tangent[2], normal[0] * tangent[1] - normal[1] * tangent[0])
            base = len(mesh["positions"])
            for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                point = tuple(0.5 * normal[axis] + (u - 0.5) * tangent[axis] + (v - 0.5) * bitangent[axis] for axis in range(3))
                mesh["positions"].append(point)
                mesh["normals"].append(normal)
                mesh["tangents"].append((*tangent, 1.0))
                mesh["uvs"].append((u, 1 - v))
            mesh["indices"].extend((base, base + 1, base + 2, base, base + 2, base + 3))
        return mesh

    @staticmethod
    def cylinder(segments: int) -> dict:
        """Returns a cylinder of radius 0.5 and height 1 with its sides and its two caps."""
        mesh = {"positions": [], "normals": [], "tangents": [], "uvs": [], "indices": []}
        for index in range(segments + 1):
            angle = 2 * math.pi * index / segments
            normal = (math.cos(angle), 0.0, -math.sin(angle))
            for height in (-0.5, 0.5):
                mesh["positions"].append((0.5 * normal[0], height, 0.5 * normal[2]))
                mesh["normals"].append(normal)
                mesh["tangents"].append((-math.sin(angle), 0.0, -math.cos(angle), 1.0))
                mesh["uvs"].append((index / segments, 0.5 - height))
        for index in range(segments):
            low, high, next_low, next_high = 2 * index, 2 * index + 1, 2 * index + 2, 2 * index + 3
            mesh["indices"].extend((low, next_low, next_high, low, next_high, high))
        for height, normal in ((0.5, (0.0, 1.0, 0.0)), (-0.5, (0.0, -1.0, 0.0))):
            center = len(mesh["positions"])
            mesh["positions"].append((0.0, height, 0.0))
            mesh["normals"].append(normal)
            mesh["tangents"].append((1.0, 0.0, 0.0, 1.0))
            mesh["uvs"].append((0.5, 0.5))
            for index in range(segments + 1):
                angle = 2 * math.pi * index / segments
                mesh["positions"].append((0.5 * math.cos(angle), height, -0.5 * math.sin(angle)))
                mesh["normals"].append(normal)
                mesh["tangents"].append((1.0, 0.0, 0.0, 1.0))
                mesh["uvs"].append((0.5 + 0.5 * math.cos(angle), 0.5 + 0.5 * math.sin(angle)))
            for index in range(segments):
                first, second = center + 1 + index, center + 2 + index
                mesh["indices"].extend((center, first, second) if height > 0 else (center, second, first))
        return mesh

    @staticmethod
    def icosphere(subdivisions: int) -> list:
        """Returns the triangles of an icosphere of radius 0.5 as a list of their corners, each a unit direction."""
        golden = (1 + math.sqrt(5)) / 2
        corners = [
            VectorMath.normalize(point)
            for point in [
                (-1, golden, 0),
                (1, golden, 0),
                (-1, -golden, 0),
                (1, -golden, 0),
                (0, -1, golden),
                (0, 1, golden),
                (0, -1, -golden),
                (0, 1, -golden),
                (golden, 0, -1),
                (golden, 0, 1),
                (-golden, 0, -1),
                (-golden, 0, 1),
            ]
        ]
        faces = [
            (0, 11, 5),
            (0, 5, 1),
            (0, 1, 7),
            (0, 7, 10),
            (0, 10, 11),
            (1, 5, 9),
            (5, 11, 4),
            (11, 10, 2),
            (10, 7, 6),
            (7, 1, 8),
            (3, 9, 4),
            (3, 4, 2),
            (3, 2, 6),
            (3, 6, 8),
            (3, 8, 9),
            (4, 9, 5),
            (2, 4, 11),
            (6, 2, 10),
            (8, 6, 7),
            (9, 8, 1),
        ]
        triangles = [tuple(corners[index] for index in face) for face in faces]
        for _ in range(subdivisions):
            finer = []
            for a, b, c in triangles:
                ab, bc, ca = (VectorMath.normalize(tuple((p + q) / 2 for p, q in zip(x, y, strict=True))) for x, y in ((a, b), (b, c), (c, a)))
                finer.extend(((a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca)))
            triangles = finer
        return triangles

    @staticmethod
    def add_mesh(builder: GltfBuilder, mesh: dict, material: int | None, index_type: str) -> int:
        primitive = {
            "attributes": {
                "POSITION": builder.accessor(mesh["positions"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
                "NORMAL": builder.accessor(mesh["normals"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "TANGENT": builder.accessor(mesh["tangents"], "float", "VEC4", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
                "TEXCOORD_0": builder.accessor(mesh["uvs"], "float", "VEC2", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
            },
            "indices": builder.accessor(mesh["indices"], index_type, "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER),
        }
        if material is not None:
            primitive["material"] = material
        return builder.add("meshes", {"name": "Mesh", "primitives": [primitive]})

    @staticmethod
    def textured_cube() -> GltfBuilder:
        builder = GltfBuilder()
        builder.document["asset"]["copyright"] = "Made for the tests of Haylen."
        image = builder.image(GltfFixtures.checker(16, (230, 120, 40, 255), (40, 90, 200, 255)), "image/png")
        sampler = builder.add("samplers", {"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497})
        texture = builder.add("textures", {"sampler": sampler, "source": image})
        material = builder.add("materials", {"name": "Checker", "pbrMetallicRoughness": {"baseColorTexture": {"index": texture}, "metallicFactor": 0.0, "roughnessFactor": 0.5}})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), material, "unsignedShort")
        builder.add("nodes", {"name": "Cube", "mesh": mesh, "extras": {"spin": True}})
        builder.add("scenes", {"name": "Scene", "nodes": [0]})
        builder.document["scene"] = 0
        return builder

    @staticmethod
    def separate_cube(files: dict) -> None:
        """Adds the cube as a `.gltf` file with its buffer and its image in files beside it, the image in another folder, named by a URI with a percent-encoded character."""
        builder = GltfFixtures.textured_cube()
        document = builder.finish("cube.bin")
        image = document["images"][0]
        start, length = document["bufferViews"][image["bufferView"]]["byteOffset"], document["bufferViews"][image["bufferView"]]["byteLength"]
        files["textures/checker-board.png"] = bytes(builder.binary[start : start + length])
        document["images"][0] = {"uri": "../textures/checker%2Dboard.png", "name": "Checker"}
        files["cube/cube.gltf"] = GltfBuilder.text(document)
        files["cube/cube.bin"] = bytes(builder.binary)

    @staticmethod
    def embedded_cube(files: dict) -> None:
        """Adds the cube as a `.gltf` file whose buffer and image are `data:` URIs."""
        builder = GltfFixtures.textured_cube()
        document = json.loads(builder.embedded())
        view = document["images"][0]["bufferView"]
        start, length = document["bufferViews"][view]["byteOffset"], document["bufferViews"][view]["byteLength"]
        document["images"][0] = {"uri": "data:image/png;base64," + base64.b64encode(bytes(builder.binary[start : start + length])).decode()}
        files["cube-embedded.gltf"] = GltfBuilder.text(document)

    @staticmethod
    def cylinder_file(files: dict) -> None:
        """Adds a cylinder with indices of 32 bits and a material with a normal, an occlusion and an emissive texture."""
        builder = GltfBuilder()
        normal = builder.add("textures", {"source": builder.image(GltfFixtures.checker(8, (128, 128, 255, 255), (150, 128, 230, 255)), "image/png")})
        occlusion = builder.add("textures", {"source": builder.image(GltfFixtures.checker(8, (255, 255, 255, 255), (200, 200, 200, 255)), "image/png")})
        material = builder.add(
            "materials",
            {
                "name": "Metal",
                "normalTexture": {"index": normal, "scale": 0.75},
                "occlusionTexture": {"index": occlusion, "strength": 0.5},
                "emissiveTexture": {"index": occlusion},
                "emissiveFactor": [0.25, 0.5, 1.0],
                "pbrMetallicRoughness": {"baseColorFactor": [0.8, 0.8, 0.85, 1.0], "metallicFactor": 1.0, "roughnessFactor": 0.25, "metallicRoughnessTexture": {"index": occlusion}},
            },
        )
        builder.add("nodes", {"name": "Cylinder", "mesh": GltfFixtures.add_mesh(builder, GltfFixtures.cylinder(24), material, "unsignedInt")})
        builder.add("scenes", {"nodes": [0]})
        files["cylinder.glb"] = builder.glb()

    @staticmethod
    def icosphere_file(files: dict) -> None:
        """Adds an icosphere without indices, with colors of four normalized bytes, and without a material, so it draws with the default material."""
        builder = GltfBuilder()
        triangles = GltfFixtures.icosphere(1)
        corners = [corner for triangle in triangles for corner in triangle]
        positions = [tuple(0.5 * value for value in corner) for corner in corners]
        colors = [(*(round(255 * (0.5 + 0.5 * value)) for value in corner), 255) for corner in corners]
        primitive = {
            "attributes": {
                "POSITION": builder.accessor(positions, "float", "VEC3"),
                "NORMAL": builder.accessor(corners, "float", "VEC3", bounds=False),
                "COLOR_0": builder.accessor(colors, "unsignedByte", "VEC4", normalized=True, bounds=False),
            }
        }
        builder.add("meshes", {"name": "Icosphere", "primitives": [primitive]})
        builder.add("nodes", {"name": "Icosphere", "mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["icosphere.glb"] = builder.glb()

    @staticmethod
    def hierarchy_file(files: dict) -> None:
        """Adds two scenes, the second the default one, with a parent given by a matrix, children that share one mesh and one child mirrored by a negative scale."""
        builder = GltfBuilder()
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), None, "unsignedByte")
        quarter = math.sqrt(0.5)
        builder.add("nodes", {"name": "Root", "matrix": [0, 0, -1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 2, 3, 1], "children": [1, 2, 3]})
        builder.add("nodes", {"name": "Left", "mesh": mesh, "translation": [-2, 0, 0]})
        builder.add("nodes", {"name": "Mirrored", "mesh": mesh, "translation": [2, 0, 0], "scale": [-1, 1, 1]})
        builder.add("nodes", {"name": "Turned", "mesh": mesh, "rotation": [0, quarter, 0, quarter], "children": [4]})
        builder.add("nodes", {"name": "Leaf"})
        builder.add("nodes", {"name": "Alone", "mesh": mesh})
        builder.add("scenes", {"name": "Solo", "nodes": [5]})
        builder.add("scenes", {"name": "Family", "nodes": [0, 5]})
        builder.document["scene"] = 1
        files["hierarchy.glb"] = builder.glb()

    @staticmethod
    def character(morphs: bool) -> GltfBuilder:
        """Returns a skinned column of three joints with two sets of joints and weights and an animation of every path of a node with every interpolation, and on request with a morph target that widens the column between its joints, whose weight the same animation moves."""
        builder = GltfBuilder()
        positions, joints, weights, more_joints, more_weights = [], [], [], [], []
        for level in range(4):
            for x, z in ((-0.25, -0.25), (0.25, -0.25), (0.25, 0.25), (-0.25, 0.25)):
                positions.append((x, float(level), z))
                lower = min(level, 2)
                joints.append((lower, min(lower + 1, 2), 0, 0))
                weights.append((0.5, 0.25, 0.0, 0.0) if lower < 2 else (0.75, 0.0, 0.0, 0.0))
                more_joints.append((0 if lower > 0 else 2, 0, 0, 0))
                more_weights.append((0.25, 0.0, 0.0, 0.0))
        indices = []
        for level in range(3):
            for side in range(4):
                a, b = level * 4 + side, level * 4 + (side + 1) % 4
                indices.extend((a, b, b + 4, a, b + 4, a + 4))
        primitive = {
            "attributes": {
                "POSITION": builder.accessor(positions, "float", "VEC3"),
                "JOINTS_0": builder.accessor(joints, "unsignedByte", "VEC4", bounds=False),
                "WEIGHTS_0": builder.accessor(weights, "float", "VEC4", bounds=False),
                "JOINTS_1": builder.accessor(more_joints, "unsignedShort", "VEC4", bounds=False),
                "WEIGHTS_1": builder.accessor(more_weights, "float", "VEC4", bounds=False),
            },
            "indices": builder.accessor(indices, "unsignedShort", "SCALAR"),
        }
        column = {"name": "Column", "primitives": [primitive]}
        if morphs:
            primitive["targets"] = [{"POSITION": builder.accessor([(x, 0.0, z) if 0.0 < y < 3.0 else (0.0, 0.0, 0.0) for x, y, z in positions], "float", "VEC3")}]
            column.update({"weights": [0.0], "extras": {"targetNames": ["swell"]}})
        mesh = builder.add("meshes", column)
        inverse = [(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -float(level), 0, 1) for level in range(3)]
        matrices = builder.accessor(inverse, "float", "MAT4", bounds=False)
        builder.add("nodes", {"name": "Character", "children": [1, 4]})
        builder.add("nodes", {"name": "Body", "mesh": mesh, "skin": 0})
        builder.add("nodes", {"name": "Hip", "children": [3]})
        builder.add("nodes", {"name": "Spine", "translation": [0, 1, 0], "children": [5]})
        builder.add("nodes", {"name": "Skeleton", "children": [2]})
        builder.add("nodes", {"name": "Head", "translation": [0, 1, 0]})
        builder.add("skins", {"name": "Rig", "inverseBindMatrices": matrices, "skeleton": 4, "joints": [2, 3, 5]})
        builder.add("scenes", {"nodes": [0]})
        times = builder.accessor([0.0, 0.5, 1.0], "float", "SCALAR")
        half = math.sqrt(0.5)
        rotations = builder.accessor([(0, 0, 0, 1), (0, 0, half, half), (0, 0, 0, 1)], "float", "VEC4", bounds=False)
        steps = builder.accessor([(0, 1, 0), (0, 1.25, 0), (0, 1, 0)], "float", "VEC3", bounds=False)
        spline = builder.accessor([(0, 0, 0), (1, 1, 1), (0, 0, 0), (0, 0, 0), (1.5, 1.5, 1.5), (0, 0, 0), (0, 0, 0), (1, 1, 1), (0, 0, 0)], "float", "VEC3", bounds=False)
        samplers = [{"input": times, "output": rotations}, {"input": times, "output": steps, "interpolation": "STEP"}, {"input": times, "output": spline, "interpolation": "CUBICSPLINE"}]
        channels = [{"sampler": 0, "target": {"node": 3, "path": "rotation"}}, {"sampler": 1, "target": {"node": 5, "path": "translation"}}, {"sampler": 2, "target": {"node": 5, "path": "scale"}}]
        if morphs:
            samplers.append({"input": times, "output": builder.accessor([0.0, 1.0, 0.0], "float", "SCALAR", bounds=False)})
            channels.append({"sampler": 3, "target": {"node": 1, "path": "weights"}})
        builder.add("animations", {"name": "Wave", "samplers": samplers, "channels": channels})
        return builder

    @staticmethod
    def morph_file(files: dict) -> None:
        """Adds a quad with two morph targets of positions, normals and tangents, the first sparse, with default weights, the weights of its node and an animation of the weights in normalized bytes."""
        builder = GltfBuilder()
        positions = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        attributes = {
            "POSITION": builder.accessor(positions, "float", "VEC3"),
            "NORMAL": builder.accessor([(0, 0, 1)] * 4, "float", "VEC3", bounds=False),
            "TANGENT": builder.accessor([(1, 0, 0, 1)] * 4, "float", "VEC4", bounds=False),
        }
        indices = builder.accessor([0, 1, 2, 0, 2, 3], "unsignedByte", "SCALAR")
        raised = builder.add(
            "accessors",
            {
                "componentType": 5126,
                "count": 4,
                "type": "VEC3",
                "min": [0, 0, 0],
                "max": [0, 0, 0.5],
                "sparse": {"count": 1, "indices": {"bufferView": builder.view(struct.pack("<B", 2)), "componentType": 5121}, "values": {"bufferView": builder.view(struct.pack("<3f", 0, 0, 0.5))}},
            },
        )
        stretched = builder.accessor([(0, 0, 0), (0.5, 0, 0), (0.5, 0, 0), (0, 0, 0)], "float", "VEC3")
        zero = builder.accessor([(0, 0, 0)] * 4, "float", "VEC3", bounds=False)
        targets = [{"POSITION": raised, "NORMAL": zero, "TANGENT": zero}, {"POSITION": stretched}]
        builder.add("meshes", {"name": "Quad", "primitives": [{"attributes": attributes, "indices": indices, "targets": targets}], "weights": [0.0, 0.5]})
        builder.add("nodes", {"name": "Quad", "mesh": 0, "weights": [0.25, 0.75]})
        builder.add("scenes", {"nodes": [0]})
        times = builder.accessor([0.0, 1.0], "float", "SCALAR")
        weights = builder.accessor([0, 255, 255, 0], "unsignedByte", "SCALAR", normalized=True, bounds=False)
        builder.add("animations", {"samplers": [{"input": times, "output": weights}], "channels": [{"sampler": 0, "target": {"node": 0, "path": "weights"}}]})
        files["morph.glb"] = builder.glb()

    @staticmethod
    def flat_skin_files(files: dict) -> None:
        """Adds triangles bent by one joint whose inverse bind matrix the reader takes but which scales its x axis to zero, so far down that the length of the axis is zero, or so far up that the length is no finite number, so the joint holds no rotation for dual quaternions."""
        for name, scale in (("skin-zero-axis.glb", 0.0), ("skin-tiny-axis.glb", 1e-30), ("skin-huge-axis.glb", 3e38)):
            builder = GltfBuilder()
            primitive = {
                "attributes": {
                    "POSITION": builder.accessor([(0, 0, 0), (1, 0, 0), (0, 1, 0)], "float", "VEC3"),
                    "JOINTS_0": builder.accessor([(0, 0, 0, 0)] * 3, "unsignedByte", "VEC4", bounds=False),
                    "WEIGHTS_0": builder.accessor([(1.0, 0.0, 0.0, 0.0)] * 3, "float", "VEC4", bounds=False),
                }
            }
            mesh = builder.add("meshes", {"name": "Triangle", "primitives": [primitive]})
            matrices = builder.accessor([(scale, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)], "float", "MAT4", bounds=False)
            builder.add("nodes", {"name": "Body", "mesh": mesh, "skin": 0})
            builder.add("nodes", {"name": "Joint"})
            builder.add("skins", {"inverseBindMatrices": matrices, "joints": [1]})
            builder.add("scenes", {"nodes": [0, 1]})
            files[name] = builder.glb()

    @staticmethod
    def duplicate_target_names_file(files: dict) -> None:
        """Adds a quad with two morph targets whose names in the extras of its mesh are the same, as some editors write them."""
        builder = GltfBuilder()
        attributes = {"POSITION": builder.accessor([(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)], "float", "VEC3")}
        raised = builder.accessor([(0, 0, 0), (0, 0, 0), (0, 0, 0.5), (0, 0, 0)], "float", "VEC3")
        indices = builder.accessor([0, 1, 2, 0, 2, 3], "unsignedByte", "SCALAR")
        builder.add(
            "meshes",
            {"name": "Quad", "primitives": [{"attributes": attributes, "indices": indices, "targets": [{"POSITION": raised}, {"POSITION": raised}]}], "extras": {"targetNames": ["Smile", "Smile"]}},
        )
        builder.add("nodes", {"name": "Quad", "mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["morph-duplicate-names.glb"] = builder.glb()

    @staticmethod
    def camera_file(files: dict) -> None:
        """Adds cameras of both projections, one perspective without a far plane, and a point, a spot and a directional light of the extension of lights, which the file uses without requiring it."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_lights_punctual"]
        lights = [
            {"name": "Bulb", "type": "point", "color": [1, 0.9, 0.8], "intensity": 20, "range": 12},
            {"name": "Beam", "type": "spot", "intensity": 40, "spot": {"innerConeAngle": 0.2, "outerConeAngle": 0.6}},
            {"name": "Sun", "type": "directional", "color": [1, 0.95, 0.9], "intensity": 3},
        ]
        builder.document["extensions"] = {"KHR_lights_punctual": {"lights": lights}}
        builder.add("cameras", {"name": "Lens", "type": "perspective", "perspective": {"aspectRatio": 1.5, "yfov": 0.8, "zfar": 100, "znear": 0.1}})
        builder.add("cameras", {"name": "Endless", "type": "perspective", "perspective": {"yfov": 1.0, "znear": 0.05}})
        builder.add("cameras", {"name": "Plan", "type": "orthographic", "orthographic": {"xmag": 4, "ymag": 3, "zfar": 50, "znear": 0}})
        for camera in range(3):
            builder.add("nodes", {"camera": camera, "translation": [0, 0, 5 + camera]})
        builder.add("nodes", {"name": "Lamp", "translation": [0, 3, 0], "extensions": {"KHR_lights_punctual": {"light": 0}}})
        builder.add("nodes", {"name": "Spot", "translation": [2, 4, 0], "rotation": [-0.7071068, 0, 0, 0.7071068], "extensions": {"KHR_lights_punctual": {"light": 1}}})
        builder.add("nodes", {"name": "Sky", "rotation": [-0.3826834, 0, 0, 0.9238795], "extensions": {"KHR_lights_punctual": {"light": 2}}})
        builder.add("scenes", {"nodes": [0, 1, 2, 3, 4, 5]})
        files["camera-light.gltf"] = GltfBuilder.text(builder.finish(None))

    @staticmethod
    def material_grid_file(files: dict) -> None:
        """Adds a grid of 7 by 7 spheres that share one sphere, with metalness growing along one axis and roughness along the other."""
        builder = GltfBuilder()
        corners = [corner for triangle in GltfFixtures.icosphere(1) for corner in triangle]
        position = builder.accessor([tuple(0.5 * value for value in corner) for corner in corners], "float", "VEC3")
        normal = builder.accessor(corners, "float", "VEC3", bounds=False)
        for row in range(7):
            for column in range(7):
                material = builder.add(
                    "materials", {"name": f"Metal {row} rough {column}", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.6, 0.2, 1.0], "metallicFactor": row / 6, "roughnessFactor": column / 6}}
                )
                mesh = builder.add("meshes", {"primitives": [{"attributes": {"POSITION": position, "NORMAL": normal}, "material": material}]})
                builder.add("nodes", {"mesh": mesh, "translation": [column * 1.25, row * 1.25, 0]})
        builder.add("scenes", {"nodes": list(range(49))})
        files["material-grid.glb"] = builder.glb()

    @staticmethod
    def textured_materials_file(files: dict) -> None:
        """Adds the cube with a base color texture of a grid of colors, a metal and roughness texture in bands and a normal map of domes, which the GLB file carries in its binary chunk, so it reads alone."""
        textures = (GltfFixtures.color_grid(), GltfFixtures.metal_roughness(), GltfFixtures.bump_normals())
        builder = GltfBuilder()
        builder.document["asset"]["copyright"] = "Made for the tests of Haylen."
        sampler = builder.add("samplers", {"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497})
        color, metal_roughness, normal = (builder.add("textures", {"sampler": sampler, "source": builder.image(data, "image/png")}) for data in textures)
        material = builder.add(
            "materials",
            {
                "name": "Textured",
                "normalTexture": {"index": normal, "scale": 1.0},
                "pbrMetallicRoughness": {"baseColorTexture": {"index": color}, "metallicRoughnessTexture": {"index": metal_roughness}, "metallicFactor": 1.0, "roughnessFactor": 1.0},
            },
        )
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), material, "unsignedShort")
        builder.add("nodes", {"name": "Cube", "mesh": mesh})
        builder.add("scenes", {"name": "Scene", "nodes": [0]})
        builder.document["scene"] = 0
        files["textured-materials.glb"] = builder.glb()

    @staticmethod
    def scaled_nodes_file(files: dict) -> None:
        """Adds a cube under a scaled parent with a mirrored and stretched scale of its own, and a mesh of points alone, for the collision shapes that nodes give."""
        builder = GltfBuilder()
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), None, "unsignedShort")
        points = builder.add("meshes", {"name": "Points", "primitives": [{"attributes": {"POSITION": builder.accessor([(0, 0, 0), (1, 0, 0), (0, 1, 0)], "float", "VEC3")}, "mode": 0}]})
        builder.add("nodes", {"name": "Root", "scale": [2, 2, 2], "children": [1]})
        builder.add("nodes", {"name": "Box", "mesh": mesh, "translation": [1, 0, 0], "scale": [1, -3, 0.5]})
        builder.add("nodes", {"name": "Points", "mesh": points})
        builder.add("scenes", {"nodes": [0, 2]})
        files["scaled-nodes.glb"] = builder.glb()

    @staticmethod
    def rigid_bodies(**values: dict) -> dict:
        """Returns the extensions of a node with the values of its rigid body."""
        return {"KHR_physics_rigid_bodies": values}

    @staticmethod
    def physics_file(files: dict) -> None:
        """Adds the rigid bodies, colliders, triggers and joints of the extensions of glTF physics: a static ground, a ball, a cart of two parts with a trigger that rides it, a door whose edge hangs on a hinge to the world, a kinematic ghost, a static cone, a hull of a mesh, a plane under everything and a trigger zone."""
        builder = GltfBuilder()
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), None, "unsignedShort")
        builder.document["extensionsUsed"] = ["KHR_implicit_shapes", "KHR_physics_rigid_bodies"]
        shapes = [
            {"type": "box", "box": {"size": [20, 1, 20]}},
            {"type": "sphere", "sphere": {"radius": 0.5}},
            {"type": "capsule", "capsule": {"height": 1, "radiusTop": 0.25, "radiusBottom": 0.25}},
            {"type": "cylinder", "cylinder": {"height": 1, "radiusTop": 0, "radiusBottom": 0.5}},
            {"type": "box"},
            {"type": "plane"},
        ]
        builder.document["extensions"] = {
            "KHR_implicit_shapes": {"shapes": shapes},
            "KHR_physics_rigid_bodies": {
                "physicsMaterials": [{"dynamicFriction": 0.8, "restitution": 0.3, "frictionCombine": "maximum"}, {"staticFriction": 0.2, "dynamicFriction": 0.1}],
                "collisionFilters": [{"collisionSystems": ["props"], "notCollideWithSystems": ["ghosts"]}, {"collisionSystems": ["ghosts"], "collideWithSystems": ["ghosts"]}],
                "physicsJoints": [
                    {
                        "limits": [{"linearAxes": [0, 1, 2], "max": 0}, {"angularAxes": [0, 2], "max": 0}, {"angularAxes": [1], "min": -1, "max": 1}],
                        "drives": [{"type": "angular", "mode": "force", "axis": 1, "velocityTarget": 2, "damping": 1000, "maxForce": 1000}],
                    }
                ],
            },
        }

        nodes = [
            {"name": "Ground", "translation": [0, -0.5, 0], "extensions": GltfFixtures.rigid_bodies(collider={"geometry": {"shape": 0}, "physicsMaterial": 0})},
            {
                "name": "Ball",
                "translation": [0, 3, 0],
                "extensions": GltfFixtures.rigid_bodies(motion={"mass": 2, "linearVelocity": [1, 0, 0]}, collider={"geometry": {"shape": 1}, "physicsMaterial": 1, "collisionFilter": 0}),
            },
            {"name": "Cart", "translation": [3, 1, 0], "children": [3, 4], "extensions": GltfFixtures.rigid_bodies(motion={}, collider={"geometry": {"shape": 4}})},
            {"name": "Wheel", "translation": [0.5, -0.5, 0], "extensions": GltfFixtures.rigid_bodies(collider={"geometry": {"shape": 1}})},
            {"name": "Rider", "translation": [0, 1, 0], "extensions": GltfFixtures.rigid_bodies(trigger={"geometry": {"shape": 4}})},
            {
                "name": "Door",
                "translation": [6, 1.5, 0],
                "scale": [1, 2, 0.2],
                "children": [12],
                "extensions": GltfFixtures.rigid_bodies(motion={"gravityFactor": 0}, collider={"geometry": {"shape": 4}}),
            },
            {"name": "Hinge", "translation": [5.5, 1.5, 0], "extensions": GltfFixtures.rigid_bodies(joint={"connectedNode": 12, "joint": 0})},
            {"name": "Ghost", "translation": [0, 3, 3], "extensions": GltfFixtures.rigid_bodies(motion={"isKinematic": True}, collider={"geometry": {"shape": 2}, "collisionFilter": 1})},
            {"name": "Cone", "translation": [-3, 0.5, 0], "extensions": GltfFixtures.rigid_bodies(collider={"geometry": {"shape": 3}})},
            {"name": "Zone", "translation": [0, 2, -5], "scale": [4, 4, 4], "extensions": GltfFixtures.rigid_bodies(trigger={"geometry": {"shape": 4}})},
            {"name": "Crate", "mesh": mesh, "translation": [-6, 2, 0], "extensions": GltfFixtures.rigid_bodies(motion={}, collider={"geometry": {"mesh": mesh, "convexHull": True}})},
            {"name": "Sea", "translation": [0, -20, 0], "extensions": GltfFixtures.rigid_bodies(collider={"geometry": {"shape": 5}})},
            {"name": "Edge", "translation": [-0.5, 0, 0]},
        ]
        for node in nodes:
            builder.add("nodes", node)
        builder.add("scenes", {"nodes": [0, 1, 2, 5, 6, 7, 8, 9, 10, 11]})
        files["physics.gltf"] = builder.embedded()

    @staticmethod
    def primitive_modes_file(files: dict) -> None:
        """Adds one primitive of each mode of glTF, each with a vertex count that its mode joins, on a circle of its own in a grid of three columns that faces the front."""
        builder = GltfBuilder()
        counts = {0: 3, 1: 4, 2: 3, 3: 3, 4: 3, 5: 4, 6: 4}
        primitives = []
        for mode, count in counts.items():
            turns = [index / count + 0.125 for index in ((0, 1, 3, 2) if mode == 5 else range(count))]
            points = [(math.cos(math.tau * turn) + 2.4 * (mode % 3), math.sin(math.tau * turn) - 2.4 * (mode // 3), 0.0) for turn in turns]
            primitives.append({"attributes": {"POSITION": builder.accessor(points, "float", "VEC3")}, "mode": mode})
        builder.add("meshes", {"primitives": primitives})
        builder.add("nodes", {"mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["primitive-modes.gltf"] = builder.embedded()

    @staticmethod
    def accessor_types_file(files: dict) -> None:
        """Adds accessors of every type with every component type that glTF stores, the columns of small matrices padded, a sparse accessor over a buffer view and an accessor of an attribute of the app. Beside the triangle of that attribute lie three squares with the same colors at their corners, in normalized bytes, in normalized shorts and in floats, each with indices of another size, and sparse values pull a corner of the last one in."""
        builder = GltfBuilder()
        builder.accessor([(1, 2, 3, 4), (5, 6, 7, 8)], "unsignedByte", "MAT2")
        builder.accessor([tuple(range(9)), tuple(range(-9, 0))], "short", "MAT3")
        builder.accessor([tuple(float(value) for value in range(16))], "float", "MAT4")
        builder.accessor([(-127, 127), (0, 64)], "byte", "VEC2", normalized=True)
        builder.accessor([(0, 32767, -32767)], "short", "VEC3", normalized=True)
        builder.accessor([(65535, 0, 1, 2)], "unsignedShort", "VEC4", normalized=True)
        builder.accessor([4000000000], "unsignedInt", "SCALAR")
        base = builder.accessor([(1.0, 1.0), (2.0, 2.0), (3.0, 3.0)], "float", "VEC2", bounds=False)
        base_view = builder.document["accessors"][base]["bufferView"]
        builder.add(
            "accessors",
            {
                "bufferView": base_view,
                "componentType": 5126,
                "count": 3,
                "type": "VEC2",
                "sparse": {
                    "count": 2,
                    "indices": {"bufferView": builder.view(struct.pack("<2H", 0, 2)), "componentType": 5123},
                    "values": {"bufferView": builder.view(struct.pack("<4f", 9, 9, 7, 7))},
                },
            },
        )
        temperature = builder.accessor([20.5, 21.0, 22.5], "float", "SCALAR")
        position = builder.accessor([(0, 0, 0), (1, 0, 0), (0, 1, 0)], "float", "VEC3")
        primitives = [{"attributes": {"POSITION": position, "_TEMPERATURE": temperature}}]
        colors = [(1, 0, 0, 1), (0, 1, 0, 1), (0, 0, 1, 1), (1, 1, 0, 1)]
        squares = [("unsignedByte", "unsignedByte", 255, (1.2, 0.0)), ("unsignedShort", "unsignedShort", 65535, (0.0, 1.2)), ("float", "unsignedInt", 1, (1.2, 1.2))]
        for component, index, one, (left, bottom) in squares:
            corners = [(left, bottom, 0), (left + 1, bottom, 0), (left + 1, bottom + 1, 0), (left, bottom + 1, 0)]
            attributes = {
                "POSITION": builder.accessor(corners, "float", "VEC3"),
                "COLOR_0": builder.accessor([tuple(one * value for value in color) for color in colors], component, "VEC4", normalized=one > 1, bounds=False),
            }
            primitives.append({"attributes": attributes, "indices": builder.accessor([0, 1, 2, 0, 2, 3], index, "SCALAR")})
        pulled = builder.document["accessors"][primitives[-1]["attributes"]["POSITION"]]
        pulled["sparse"] = {
            "count": 1,
            "indices": {"bufferView": builder.view(struct.pack("<I", 2)), "componentType": 5125},
            "values": {"bufferView": builder.view(struct.pack("<3f", 1.5, 1.5, 0))},
        }
        builder.add("meshes", {"primitives": primitives})
        builder.add("nodes", {"mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["accessor-types.gltf"] = builder.embedded()

    @staticmethod
    def interleaved_file(files: dict) -> None:
        """Adds a triangle whose positions, normals and texture coordinates interleave in one buffer view with a stride of 32 bytes."""
        builder = GltfBuilder()
        vertices = [((0, 0, 0), (0, 0, 1), (0, 0)), ((1, 0, 0), (0, 0, 1), (1, 0)), ((0, 1, 0), (0, 0, 1), (0, 1))]
        data = b"".join(struct.pack("<8f", *position, *normal, *uv) for position, normal, uv in vertices)
        view = builder.view(data, stride=32, target=GltfBuilder.ARRAY_BUFFER)
        position = builder.add("accessors", {"bufferView": view, "byteOffset": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 0]})
        normal = builder.add("accessors", {"bufferView": view, "byteOffset": 12, "componentType": 5126, "count": 3, "type": "VEC3"})
        uv = builder.add("accessors", {"bufferView": view, "byteOffset": 24, "componentType": 5126, "count": 3, "type": "VEC2"})
        builder.add("meshes", {"primitives": [{"attributes": {"POSITION": position, "NORMAL": normal, "TEXCOORD_0": uv}}]})
        builder.add("nodes", {"mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["interleaved.glb"] = builder.glb()

    @staticmethod
    def samplers_file(files: dict) -> None:
        """Adds textures with every filter and wrap mode, a JPEG image in a buffer view and a PNG image in a `data:` URI, and materials of every alpha mode, double-sided, that read a second set of texture coordinates. A row of triangles shows those materials, and a square above them for each sampler repeats its texture twice along each side."""
        builder = GltfBuilder()
        jpeg = builder.image(GltfFixtures.gray_checker(), "image/jpeg")
        png = builder.add("images", {"uri": "data:image/png;base64," + base64.b64encode(GltfFixtures.checker(4, (255, 255, 255, 255), (0, 0, 0, 128))).decode()})
        filters = [(9728, 9728), (9729, 9729), (9728, 9984), (9729, 9985), (9728, 9986), (9729, 9987)]
        wraps = [(33071, 33648), (33648, 10497), (10497, 33071)]
        for index, (magnify, minify) in enumerate(filters):
            wrap_s, wrap_t = wraps[index % 3]
            sampler = builder.add("samplers", {"magFilter": magnify, "minFilter": minify, "wrapS": wrap_s, "wrapT": wrap_t})
            builder.add("textures", {"sampler": sampler, "source": jpeg if index % 2 == 0 else png})
        builder.add("textures", {"source": png})
        builder.add("materials", {"name": "Masked", "alphaMode": "MASK", "alphaCutoff": 0.25, "doubleSided": True, "pbrMetallicRoughness": {"baseColorTexture": {"index": 1, "texCoord": 1}}})
        builder.add("materials", {"name": "Blended", "alphaMode": "BLEND", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 0.5], "baseColorTexture": {"index": 6}}})
        builder.add("materials", {"name": "Solid", "alphaMode": "OPAQUE"})
        first = builder.accessor([(0, 0), (1, 0), (0, 1)], "float", "VEC2", bounds=False)
        second = builder.accessor([(0, 0), (65535, 0), (0, 65535)], "unsignedShort", "VEC2", normalized=True, bounds=False)
        colors = builder.accessor([(1, 0, 0), (0, 1, 0), (0, 0, 1)], "float", "VEC3", bounds=False)
        primitives = []
        for material in range(3):
            left = 1.1 * material
            positions = builder.accessor([(left, 0, 0), (left + 1, 0, 0), (left, 1, 0)], "float", "VEC3")
            primitives.append({"attributes": {"POSITION": positions, "TEXCOORD_0": first, "TEXCOORD_1": second, "COLOR_0": colors}, "material": material})

        twice = builder.accessor([(0, 2), (2, 2), (2, 0), (0, 0)], "float", "VEC2", bounds=False)
        indices = builder.accessor([0, 1, 2, 0, 2, 3], "unsignedByte", "SCALAR")
        for sampler in range(len(filters)):
            material = builder.add("materials", {"name": f"Sampler {sampler}", "pbrMetallicRoughness": {"baseColorTexture": {"index": sampler}, "metallicFactor": 0.0}})
            left, bottom = 1.1 * (sampler % 3), 1.1 * (sampler // 3 + 1)
            positions = builder.accessor([(left, bottom, 0), (left + 1, bottom, 0), (left + 1, bottom + 1, 0), (left, bottom + 1, 0)], "float", "VEC3")
            primitives.append({"attributes": {"POSITION": positions, "TEXCOORD_0": twice}, "indices": indices, "material": material})
        builder.add("meshes", {"primitives": primitives})
        builder.add("nodes", {"mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["samplers.gltf"] = builder.embedded()

    @staticmethod
    def webp_file(files: dict) -> None:
        """Adds a texture whose WebP image, made by the encoder of libwebp from `engine/tests/data/images/checker.png`, replaces its PNG fallback through the extension `EXT_texture_webp`."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_texture_webp"]
        webp = (Repository.ENGINE / "tests" / "data" / "images" / "checker-lossless.webp").read_bytes()
        fallback = builder.image(GltfFixtures.checker(16, (220, 60, 40, 255), (40, 160, 90, 255)), "image/png")
        image = builder.image(webp, "image/webp")
        texture = builder.add("textures", {"source": fallback, "extensions": {"EXT_texture_webp": {"source": image}}})
        builder.add("materials", {"pbrMetallicRoughness": {"baseColorTexture": {"index": texture}}})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), 0, "unsignedShort")
        builder.add("nodes", {"mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["texture-webp.glb"] = builder.glb()

    @staticmethod
    def basisu_file(files: dict) -> None:
        """Adds a texture whose KTX2 image of ETC1S, made by the encoder of Basis Universal from 8 by 8 pixels of red on the left and blue on the right, replaces its PNG fallback through the extension `KHR_texture_basisu`, and a clearcoat map that reads the same texture."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_materials_clearcoat", "KHR_texture_basisu"]
        ktx2 = (Repository.ENGINE / "tests" / "data" / "images" / "basis-opaque-etc1s.ktx2").read_bytes()
        fallback = builder.image(GltfFixtures.checker(8, (220, 40, 40, 255), (40, 40, 220, 255)), "image/png")
        image = builder.image(ktx2, "image/ktx2")
        texture = builder.add("textures", {"source": fallback, "extensions": {"KHR_texture_basisu": {"source": image}}})
        clearcoat = {"KHR_materials_clearcoat": {"clearcoatFactor": 1, "clearcoatTexture": {"index": texture}}}
        builder.add("materials", {"pbrMetallicRoughness": {"baseColorTexture": {"index": texture}}, "extensions": clearcoat})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), 0, "unsignedShort")
        builder.add("nodes", {"mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["texture-basisu.glb"] = builder.glb()

    @staticmethod
    def transmission_file(files: dict) -> None:
        """Adds a glass cube whose transmission texture in bands and thickness texture in a checker reach the maps of its material through the extensions of transmission and volume."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_materials_transmission", "KHR_materials_volume"]
        bands = builder.add("textures", {"source": builder.image(GltfFixtures.metal_roughness(), "image/png")})
        checker = builder.add("textures", {"source": builder.image(GltfFixtures.gray_checker(), "image/jpeg")})
        transmission = {"transmissionFactor": 1.0, "transmissionTexture": {"index": bands}}
        volume = {"thicknessFactor": 0.5, "thicknessTexture": {"index": checker}, "attenuationDistance": 2.0, "attenuationColor": [0.9, 1.0, 0.95]}
        builder.add("materials", {"name": "Glass", "alphaMode": "BLEND", "extensions": {"KHR_materials_transmission": transmission, "KHR_materials_volume": volume}})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), 0, "unsignedShort")
        builder.add("nodes", {"name": "Glass", "mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["transmission-volume.glb"] = builder.glb()

    @staticmethod
    def transmission_mask_file(files: dict) -> None:
        """Adds a cube of red glass whose base color texture in a checker cuts every second cell away through the alpha mode `MASK`, next to the extension of transmission."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_materials_transmission"]
        checker = builder.add("textures", {"source": builder.image(GltfFixtures.checker(8, (220, 60, 50, 255), (220, 60, 50, 0)), "image/png")})
        surface = {"baseColorTexture": {"index": checker}, "metallicFactor": 0.0, "roughnessFactor": 0.1}
        transmission = {"KHR_materials_transmission": {"transmissionFactor": 1.0}}
        builder.add("materials", {"name": "Lattice", "alphaMode": "MASK", "alphaCutoff": 0.4, "pbrMetallicRoughness": surface, "extensions": transmission})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), 0, "unsignedShort")
        builder.add("nodes", {"name": "Lattice", "mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["transmission-mask.glb"] = builder.glb()

    @staticmethod
    def retroreflection_file(files: dict) -> None:
        """Adds a sign cube whose retroreflection texture in a checker reaches the map of its material through the extension of retroreflection, next to the factor that it scales."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_materials_retroreflection"]
        checker = builder.add("textures", {"source": builder.image(GltfFixtures.gray_checker(), "image/jpeg")})
        retroreflection = {"retroreflectionFactor": 0.8, "retroreflectionTexture": {"index": checker}}
        builder.add(
            "materials", {"name": "Sign", "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.7, 0.1, 1.0], "roughnessFactor": 0.4}, "extensions": {"KHR_materials_retroreflection": retroreflection}}
        )
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), 0, "unsignedShort")
        builder.add("nodes", {"name": "Sign", "mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["retroreflection.glb"] = builder.glb()

    @staticmethod
    def material_variants_file(files: dict) -> None:
        """Adds a box painted red whose variants of materials `Red`, `Blue` and `Green` show it in its own red, in blue and in green through the extension of the variants of materials."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_materials_variants"]
        builder.document["extensions"] = {"KHR_materials_variants": {"variants": [{"name": "Red"}, {"name": "Blue"}, {"name": "Green"}]}}
        for name, color in (("Red", [0.8, 0.1, 0.1, 1.0]), ("Blue", [0.1, 0.2, 0.8, 1.0]), ("Green", [0.1, 0.7, 0.2, 1.0])):
            builder.add("materials", {"name": name, "pbrMetallicRoughness": {"baseColorFactor": color, "roughnessFactor": 0.5}})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), 0, "unsignedShort")
        mappings = [{"material": 1, "variants": [1]}, {"material": 2, "variants": [2], "name": "Painted green"}]
        builder.document["meshes"][mesh]["primitives"][0]["extensions"] = {"KHR_materials_variants": {"mappings": mappings}}
        builder.add("nodes", {"name": "Box", "mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["material-variants.glb"] = builder.glb()

    @staticmethod
    def node_metadata_file(files: dict) -> None:
        """Adds three boxes, one hidden through the extension of visibility and one that a person may neither select nor hover over, with the packets of metadata of the file and of a box through the extension of XMP metadata."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_node_hoverability", "KHR_node_selectability", "KHR_node_visibility", "KHR_xmp_json_ld"]
        context = {"dc": "http://purl.org/dc/elements/1.1/", "xmpRights": "http://ns.adobe.com/xap/1.0/rights/"}
        license_packet = {"@context": context, "dc:title": "Boxes", "dc:creator": ["Haylen"], "xmpRights:UsageTerms": "MIT License"}
        box_packet = {"@context": context, "dc:title": "Locked box"}
        builder.document["extensions"] = {"KHR_xmp_json_ld": {"packets": [license_packet, box_packet]}}
        builder.document["asset"]["extensions"] = {"KHR_xmp_json_ld": {"packet": 0}}
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), None, "unsignedShort")
        builder.add("nodes", {"name": "Shown", "mesh": mesh})
        builder.add("nodes", {"name": "Hidden", "mesh": mesh, "translation": [2, 0, 0], "extensions": {"KHR_node_visibility": {"visible": False}}})
        locked = {"KHR_node_selectability": {"selectable": False}, "KHR_node_hoverability": {"hoverable": False}, "KHR_xmp_json_ld": {"packet": 1}}
        builder.add("nodes", {"name": "Locked", "mesh": mesh, "translation": [4, 0, 0], "extensions": locked})
        builder.add("scenes", {"nodes": [0, 1, 2]})
        files["node-metadata.glb"] = builder.glb()

    @staticmethod
    def float64_file(files: dict) -> None:
        """Adds a triangle about the radius of the Earth away from the origin, whose positions and the times and translations of its animation hold doubles through the extension of doubles, with digits that a float loses."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_accessor_float64"]
        builder.document["extensionsRequired"] = ["KHR_accessor_float64"]
        radius = 6378137.0
        positions = [(radius + 0.125, 0.0, 0.0), (radius + 1.125, 0.0, 0.0), (radius + 0.125, 1.0, 0.0)]
        attributes = {
            "POSITION": builder.accessor(positions, "double", "VEC3", target=GltfBuilder.ARRAY_BUFFER),
            "NORMAL": builder.accessor([(0.0, 0.0, 1.0)] * 3, "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False),
        }
        indices = builder.accessor([0, 1, 2], "unsignedShort", "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER)
        mesh = builder.add("meshes", {"name": "Far", "primitives": [{"attributes": attributes, "indices": indices}]})
        builder.add("nodes", {"name": "Far", "mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        times = builder.accessor([0.0, 0.5, 1.0], "double", "SCALAR")
        moves = builder.accessor([(0.0, 0.0, 0.0), (0.000001, 0.0, 0.0), (0.000002, 0.0, 0.0)], "double", "VEC3", bounds=False)
        sampler = {"input": times, "output": moves}
        builder.add("animations", {"name": "Drift", "samplers": [sampler], "channels": [{"sampler": 0, "target": {"node": 0, "path": "translation"}}]})
        files["float64.glb"] = builder.glb()

    @staticmethod
    def instancing_file(files: dict) -> None:
        """Adds three copies of the cube on one node through the extension of copies, the second stretched upward and the third turned a quarter about the vertical by a rotation of normalized shorts and halved, with an attribute of the app that numbers them."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_mesh_gpu_instancing"]
        builder.document["extensionsRequired"] = ["EXT_mesh_gpu_instancing"]
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), None, "unsignedShort")
        quarter = round(math.sqrt(0.5) * 32767)
        attributes = {
            "TRANSLATION": builder.accessor([(0.0, 0.0, 0.0), (2.0, 0.0, 0.0), (4.0, 0.0, 0.0)], "float", "VEC3", bounds=False),
            "ROTATION": builder.accessor([(0, 0, 0, 32767), (0, 0, 0, 32767), (0, quarter, 0, quarter)], "short", "VEC4", normalized=True, bounds=False),
            "SCALE": builder.accessor([(1.0, 1.0, 1.0), (1.0, 2.0, 1.0), (0.5, 0.5, 0.5)], "float", "VEC3", bounds=False),
            "_ID": builder.accessor([0.0, 1.0, 2.0], "float", "SCALAR", bounds=False),
        }
        builder.add("nodes", {"name": "Fence", "mesh": mesh, "extensions": {"EXT_mesh_gpu_instancing": {"attributes": attributes}}})
        builder.add("nodes", {"name": "Single", "mesh": mesh, "translation": [0, 3, 0]})
        builder.add("scenes", {"nodes": [0, 1]})
        files["instancing.glb"] = builder.glb()

    @staticmethod
    def lod_file(files: dict) -> None:
        """Adds a cube with two lower levels of detail of `MSFT_lod`, a second cube and a triangle, with the shares of the screen of `MSFT_screencoverage` and one more below which nothing draws, all three of a material whose two lower levels of `MSFT_lod` are lighter materials."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["MSFT_lod"]
        fine = builder.add("materials", {"name": "Fine", "pbrMetallicRoughness": {"baseColorFactor": [0.8, 0.6, 0.4, 1.0]}})
        coarse = builder.add("materials", {"name": "Coarse", "pbrMetallicRoughness": {"baseColorFactor": [0.6, 0.6, 0.6, 1.0]}})
        rough = builder.add("materials", {"name": "Rough", "pbrMetallicRoughness": {"baseColorFactor": [0.5, 0.5, 0.5, 1.0]}})
        builder.document["materials"][fine]["extensions"] = {"MSFT_lod": {"ids": [coarse, rough]}}
        triangle = {
            "positions": [(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (0.0, 0.5, 0.0)],
            "normals": [(0.0, 0.0, 1.0)] * 3,
            "tangents": [(1.0, 0.0, 0.0, 1.0)] * 3,
            "uvs": [(0.0, 1.0), (1.0, 1.0), (0.5, 0.0)],
            "indices": [0, 1, 2],
        }
        high = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), fine, "unsignedShort")
        medium = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), fine, "unsignedShort")
        low = GltfFixtures.add_mesh(builder, triangle, fine, "unsignedShort")
        lod = {"MSFT_lod": {"ids": [1, 2]}}
        builder.add("nodes", {"name": "Rock", "mesh": high, "translation": [0, 1, 0], "extensions": lod, "extras": {"MSFT_screencoverage": [0.25, 0.04, 0.0025]}})
        builder.add("nodes", {"name": "Rock medium", "mesh": medium})
        builder.add("nodes", {"name": "Rock low", "mesh": low})
        builder.add("scenes", {"nodes": [0]})
        files["lod.glb"] = builder.glb()

    @staticmethod
    def skinned_lod_file(files: dict) -> None:
        """Adds a triangle on the joint of a trunk with a smaller one of the joint of an arm inside its outline, and a lower level of detail of `MSFT_lod` that leaves the triangle of the arm out, so both levels fill one box while only the finer one follows the arm."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["MSFT_lod"]
        trunk = [(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (0.0, 0.5, 0.0)]
        arm = [(-0.1, -0.1, 0.0), (0.1, -0.1, 0.0), (0.0, 0.1, 0.0)]
        meshes = []
        for name, positions, joints in (("Fine", trunk + arm, [0] * 3 + [1] * 3), ("Coarse", trunk, [0] * 3)):
            attributes = {
                "POSITION": builder.accessor(positions, "float", "VEC3"),
                "NORMAL": builder.accessor([(0.0, 0.0, 1.0)] * len(positions), "float", "VEC3", bounds=False),
                "JOINTS_0": builder.accessor([(joint, 0, 0, 0) for joint in joints], "unsignedByte", "VEC4", bounds=False),
                "WEIGHTS_0": builder.accessor([(1.0, 0.0, 0.0, 0.0)] * len(positions), "float", "VEC4", bounds=False),
            }
            indices = builder.accessor(list(range(len(positions))), "unsignedShort", "SCALAR")
            meshes.append(builder.add("meshes", {"name": name, "primitives": [{"attributes": attributes, "indices": indices}]}))
        builder.add("nodes", {"name": "Body", "mesh": meshes[0], "skin": 0, "extensions": {"MSFT_lod": {"ids": [1]}}, "extras": {"MSFT_screencoverage": [0.25, 0.0]}})
        builder.add("nodes", {"name": "Body low", "mesh": meshes[1], "skin": 0})
        builder.add("nodes", {"name": "Trunk", "children": [3]})
        builder.add("nodes", {"name": "Arm"})
        builder.add("skins", {"joints": [2, 3]})
        builder.add("scenes", {"nodes": [0, 2]})
        files["skinned-lod.glb"] = builder.glb()

    @staticmethod
    def image_light_file(files: dict) -> None:
        """Adds a cube in a scene with an image-based light of `EXT_lights_image_based`, turned a quarter around the up axis with an intensity of 2, whose harmonics of irradiance give a radiance of (1, 0.5, 0) in the constant band and (1, 0, 0) in the first harmonic of the first band, with a sharp level of six PNG faces of 16 pixels in RGBD, the first an orange of high dynamic range whose alpha halves it, and a rough level of six JPEG faces of 8 pixels."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_lights_image_based"]
        colors = [(255, 128, 0, 128), (90, 184, 201, 255), (124, 195, 91, 255), (178, 91, 201, 255), (91, 120, 224, 255), (224, 194, 90, 255)]
        sharp = []
        for color in colors:
            face = Image.blank(16, 16)
            face.pixels[:] = bytes(color) * 256
            sharp.append(builder.image(face.encode(0), "image/png"))
        rough = [builder.image(JpegImage(8, 8, bytes([96 + 16 * index]) * 64).encode(), "image/jpeg") for index in range(6)]
        coefficients = [[0.0, 0.0, 0.0] for _ in range(9)]
        coefficients[0] = [math.pi, math.pi / 2, 0.0]
        coefficients[1] = [2 * math.pi / 3, 0.0, 0.0]
        turn = math.sqrt(0.5)
        light = {"name": "Studio", "rotation": [turn, 0.0, 0.0, turn], "intensity": 2.0, "irradianceCoefficients": coefficients, "specularImageSize": 16, "specularImages": [sharp, rough]}
        builder.document["extensions"] = {"EXT_lights_image_based": {"lights": [light]}}
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), None, "unsignedShort")
        builder.add("nodes", {"name": "Product", "mesh": mesh})
        builder.add("scenes", {"nodes": [0], "extensions": {"EXT_lights_image_based": {"light": 0}}})
        files["image-light.glb"] = builder.glb()

    @staticmethod
    def light_profile_files(files: dict) -> None:
        """Adds the IES file of a desk lamp of type C, whose 800 candela straight down fade to nothing straight up, and two lamps of `EXT_lights_ies`: a desk lamp of that profile in a buffer view, twice as bright in a warm color, and a hall lamp that places a point light of `KHR_lights_punctual` besides a profile of a `data:` URI that is half as bright."""
        desk = b"IESNA:LM-63-2002\n[TEST] Haylen\n[MANUFAC] Haylen\nTILT=NONE\n1 1000 1 5 1 1 2 0 0 0\n1 1 100\n0 45 90 135 180\n0\n800 600 200 50 0\n"
        hall = b"IESNA:LM-63-2002\nTILT=NONE\n1 1000 0.5 2 1 1 2 0 0 0\n1 1 100\n0 180\n0\n800 0\n"
        files["desk-lamp.ies"] = desk
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_lights_ies", "KHR_lights_punctual"]
        profiles = [
            {"name": "Desk", "bufferView": builder.view(desk), "mimeType": "application/x-ies-lm-63"},
            {"name": "Hall", "uri": "data:application/x-ies-lm-63;base64," + base64.b64encode(hall).decode()},
        ]
        builder.document["extensions"] = {"EXT_lights_ies": {"lights": profiles}, "KHR_lights_punctual": {"lights": [{"name": "Fill", "type": "point", "intensity": 5, "range": 4}]}}
        builder.add("nodes", {"name": "Desk Lamp", "translation": [0, 2, 0], "extensions": {"EXT_lights_ies": {"light": 0, "multiplier": 2, "color": [1, 0.5, 0.25]}}})
        builder.add("nodes", {"name": "Hall Lamp", "translation": [3, 3, 0], "extensions": {"KHR_lights_punctual": {"light": 0}, "EXT_lights_ies": {"light": 1}}})
        builder.add("scenes", {"nodes": [0, 1]})
        files["light-profile.glb"] = builder.glb()

    @staticmethod
    def video_file(files: dict) -> None:
        """Adds two cubes whose base color textures play videos of `KHR_texture_video`: a screen that shows a checker until its video plays by itself, over and over, and a panel without an image whose video starts at a quarter of a second, with an animation over one second that moves the playhead of the panel from 0 to 0.8 seconds. The videos hold only the first bytes of their formats, since the tests decode them with a decoder of their own."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_animation_pointer", "KHR_texture_video"]
        builder.document["extensionsRequired"] = ["KHR_texture_video"]
        videos = [
            {"name": "Loop", "bufferView": builder.view(b"\x1aE\xdf\xa3 loop"), "mimeType": "video/webm;codecs=vp9"},
            {"name": "Lesson", "bufferView": builder.view(b"\x00\x00\x00\x0cftypisom"), "mimeType": "video/mp4"},
        ]
        builder.document["extensions"] = {"KHR_texture_video": {"videos": videos}}
        poster = builder.image(GltfFixtures.checker(8, (255, 255, 255, 255), (40, 80, 160, 255)), "image/png")
        screen = builder.add("textures", {"source": poster, "extensions": {"KHR_texture_video": {"source": 0, "autoplay": True, "loop": True}}})
        panel = builder.add("textures", {"extensions": {"KHR_texture_video": {"source": 1, "playhead": 0.25}}})
        for name, texture, place in (("Screen", screen, -1), ("Panel", panel, 1)):
            material = builder.add("materials", {"name": name, "pbrMetallicRoughness": {"baseColorTexture": {"index": texture}}})
            mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), material, "unsignedShort")
            builder.add("nodes", {"name": name, "mesh": mesh, "translation": [place, 0, 0]})
        builder.add("scenes", {"nodes": [0, 1]})
        sampler = {"input": builder.accessor([0.0, 1.0], "float", "SCALAR"), "output": builder.accessor([0.0, 0.8], "float", "SCALAR", bounds=False)}
        channel = {"sampler": 0, "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": "/textures/1/extensions/KHR_texture_video/playhead"}}}}
        builder.add("animations", {"name": "Lesson", "samplers": [sampler], "channels": [channel]})
        files["texture-video.glb"] = builder.glb()

    @staticmethod
    def tone(frequencies: tuple) -> bytes:
        """Returns a WAV file of a tenth of a second of sines of 0.4 at whole multiples of 10 hertz, so it loops without a seam, with one channel of 16 bits at 8000 hertz."""
        rate = 8000
        samples = [round(32767 * sum(0.4 * math.sin(2 * math.pi * frequency * frame / rate) for frequency in frequencies)) for frame in range(rate // 10)]
        data = struct.pack(f"<{len(samples)}h", *samples)
        return struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + len(data), b"WAVE", b"fmt ", 16, 1, 1, rate, rate * 2, 2, 16, b"data", len(data)) + data

    @staticmethod
    def audio_graph_file(files: dict) -> None:
        """Adds a scene with a global emitter, which an audio graph of `KHR_audio_graph` feeds with the engine that plays from the start, a sound of 200 and 2000 hertz whose higher tone a lowpass takes away before a gain halves the rest, and a node with a positional emitter of `KHR_audio_emitter` for a horn of 1000 hertz that waits to be played, with an animation that keeps the gain of the graph at 0."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_animation_pointer", "KHR_audio_emitter", "KHR_audio_graph"]
        audio = [{"name": name, "bufferView": builder.view(GltfFixtures.tone(frequencies)), "mimeType": "audio/wav"} for name, frequencies in (("Engine", (200, 2000)), ("Horn", (1000,)))]
        sources = [{"name": "Engine", "audio": 0, "loop": True, "autoPlay": True}, {"name": "Horn", "audio": 1, "loop": True}]
        emitters = [{"name": "Everywhere", "type": "global"}, {"name": "Roof", "type": "positional", "sources": [1], "positional": {"refDistance": 2}}]
        graph = {
            "name": "Muffler",
            "nodes": [{"kind": "lowpass", "params": {"frequency": 400, "qualityFactor": 0.7071}}, {"kind": "gain", "label": "Level", "params": {"gain": 0.5}}],
            "connections": [{"from": {"node": 0}, "to": {"node": 1}}],
            "inputs": [{"source": 0, "node": 0}],
            "outputs": [{"node": 1, "emitter": 0}],
        }
        builder.document["extensions"] = {"KHR_audio_emitter": {"audio": audio, "sources": sources, "emitters": emitters}, "KHR_audio_graph": {"graphs": [graph]}}
        builder.add("nodes", {"name": "Car", "translation": [0, 0, -1], "extensions": {"KHR_audio_emitter": {"emitter": 1}}})
        builder.add("scenes", {"nodes": [0], "extensions": {"KHR_audio_emitter": {"emitters": [0]}}})
        sampler = {"input": builder.accessor([0.0, 1.0], "float", "SCALAR"), "output": builder.accessor([0.0, 0.0], "float", "SCALAR", bounds=False)}
        channel = {"sampler": 0, "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": "/extensions/KHR_audio_graph/graphs/0/nodes/1/params/gain"}}}}
        builder.add("animations", {"name": "Quiet", "samplers": [sampler], "channels": [channel]})
        files["audio-graph.glb"] = builder.glb()

    @staticmethod
    def procedural_file(files: dict) -> None:
        """Adds three cubes whose textures come from graphs of `KHR_texture_procedurals`: a floor whose base color is a checker of red and blue in 4 squares along each side, a cloth whose graph in the form of lists gives half of the light of an image as its metal and roughness and whose clearcoat grows rougher from left to right, and a world whose graph reads the position of the surface, which no texture shows, so its image of one gray pixel shows in its place."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_texture_procedurals_mx_1_39", "KHR_materials_clearcoat", "KHR_texture_procedurals"]
        gray = Image.blank(1, 1)
        gray.pixels[:] = bytes((128, 128, 128, 255))
        fallback = builder.add("textures", {"source": builder.image(gray.encode(0), "image/png")})
        weave = builder.add("textures", {"source": builder.image(GltfFixtures.checker(8, (0, 200, 100, 255), (0, 40, 240, 255)), "image/png")})
        checkers = {
            "name": "Checkers",
            "nodetype": "nodegraph",
            "type": "color3",
            "inputs": {"paint": {"nodetype": "input", "type": "color3", "value": [1.0, 0.0, 0.0]}},
            "nodes": [
                {"name": "place", "nodetype": "texcoord", "type": "vector2", "outputs": {"out": {"nodetype": "output", "type": "vector2"}}},
                {
                    "name": "squares",
                    "nodetype": "checkerboard",
                    "type": "color3",
                    "inputs": {
                        "color1": {"nodetype": "input", "type": "color3", "input": "paint"},
                        "color2": {"nodetype": "input", "type": "color3", "value": [0.0, 0.0, 1.0]},
                        "uvtiling": {"nodetype": "input", "type": "vector2", "value": [4.0, 4.0]},
                        "texcoord": {"nodetype": "input", "type": "vector2", "node": 0, "output": "out"},
                    },
                    "outputs": {"out": {"nodetype": "output", "type": "color3"}},
                },
            ],
            "outputs": {"color": {"nodetype": "output", "type": "color3", "node": 1, "output": "out"}},
        }
        cloth = {
            "name": "Cloth",
            "nodetype": "nodegraph",
            "type": "multioutput",
            "inputs": [{"name": "share", "nodetype": "input", "type": "float", "value": 0.5}],
            "nodes": [
                {
                    "name": "threads",
                    "nodetype": "image",
                    "type": "color3",
                    "inputs": [{"name": "file", "nodetype": "input", "type": "filename", "texture": weave}],
                    "outputs": [{"name": "out", "nodetype": "output", "type": "color3"}],
                },
                {
                    "name": "faded",
                    "nodetype": "multiply",
                    "type": "color3",
                    "inputs": [{"name": "in1", "nodetype": "input", "type": "color3", "node": 0}, {"name": "in2", "nodetype": "input", "type": "float", "input": 0}],
                    "outputs": [{"name": "out", "nodetype": "output", "type": "color3"}],
                },
                {
                    "name": "wear",
                    "nodetype": "ramplr",
                    "type": "float",
                    "inputs": [{"name": "valuer", "nodetype": "input", "type": "float", "value": 1.0}],
                    "outputs": [{"name": "out", "nodetype": "output", "type": "float"}],
                },
            ],
            "outputs": [{"name": "threads", "nodetype": "output", "type": "color3", "node": 1}, {"name": "wear", "nodetype": "output", "type": "float", "node": 2}],
        }
        world = {
            "name": "World",
            "nodetype": "nodegraph",
            "type": "vector3",
            "nodes": [{"name": "place", "nodetype": "position", "type": "vector3", "outputs": {"out": {"nodetype": "output", "type": "vector3"}}}],
            "outputs": {"out": {"nodetype": "output", "type": "vector3", "node": 0}},
        }
        builder.document["extensions"] = {"KHR_texture_procedurals": {"procedurals": [checkers, cloth, world]}}

        floor, threads, wear, place = (
            {"index": fallback, "extensions": {"KHR_texture_procedurals": {"index": graph, "output": output}}} for graph, output in ((0, "color"), (1, 0), (1, 1), (2, "out"))
        )
        materials = [
            {"name": "Floor", "pbrMetallicRoughness": {"baseColorTexture": floor}},
            {
                "name": "Cloth",
                "pbrMetallicRoughness": {"metallicRoughnessTexture": threads},
                "extensions": {"KHR_materials_clearcoat": {"clearcoatFactor": 1.0, "clearcoatRoughnessFactor": 1.0, "clearcoatRoughnessTexture": wear}},
            },
            {"name": "World", "pbrMetallicRoughness": {"baseColorTexture": place}},
        ]
        for index, material in enumerate(materials):
            mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), builder.add("materials", material), "unsignedShort")
            builder.add("nodes", {"name": material["name"], "mesh": mesh, "translation": [2 * index - 2, 0, 0]})
        builder.add("scenes", {"nodes": [0, 1, 2]})
        files["texture-procedural.glb"] = builder.glb()

    @staticmethod
    def procedural_wall_file(files: dict) -> None:
        """Adds an unlit wall of 1 meter, a `.gltf` file that holds everything it reads, whose base color is a graph of `KHR_texture_procedurals`: a checker in 4 squares along each side of blue squares and of squares that show the part of an image under them, whose four quarters are orange, green, white and purple."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_texture_procedurals_mx_1_39", "KHR_materials_unlit", "KHR_texture_procedurals"]
        colors = ((255, 128, 0, 255), (0, 255, 0, 255), (255, 255, 255, 255), (128, 0, 128, 255))
        quarters = Image.blank(8, 8)
        quarters.pixels[:] = b"".join(bytes(colors[row // 4 * 2 + column // 4]) for row in range(8) for column in range(8))
        picture = builder.add("textures", {"source": builder.image(quarters.encode(0), "image/png")})
        tiles = {
            "name": "Tiles",
            "nodetype": "nodegraph",
            "type": "color3",
            "nodes": [
                {"name": "place", "nodetype": "texcoord", "type": "vector2", "outputs": {"out": {"nodetype": "output", "type": "vector2"}}},
                {
                    "name": "picture",
                    "nodetype": "image",
                    "type": "color3",
                    "inputs": {"file": {"nodetype": "input", "type": "filename", "texture": picture}, "texcoord": {"nodetype": "input", "type": "vector2", "node": 0, "output": "out"}},
                    "outputs": {"out": {"nodetype": "output", "type": "color3"}},
                },
                {
                    "name": "squares",
                    "nodetype": "checkerboard",
                    "type": "color3",
                    "inputs": {
                        "color1": {"nodetype": "input", "type": "color3", "node": 1, "output": "out"},
                        "color2": {"nodetype": "input", "type": "color3", "value": [0.0, 0.0, 1.0]},
                        "uvtiling": {"nodetype": "input", "type": "vector2", "value": [4.0, 4.0]},
                        "texcoord": {"nodetype": "input", "type": "vector2", "node": 0, "output": "out"},
                    },
                    "outputs": {"out": {"nodetype": "output", "type": "color3"}},
                },
            ],
            "outputs": {"color": {"nodetype": "output", "type": "color3", "node": 2, "output": "out"}},
        }
        builder.document["extensions"] = {"KHR_texture_procedurals": {"procedurals": [tiles]}}
        base = {"index": picture, "extensions": {"KHR_texture_procedurals": {"index": 0, "output": "color"}}}
        material = builder.add("materials", {"name": "Tiles", "pbrMetallicRoughness": {"baseColorTexture": base, "metallicFactor": 0}, "extensions": {"KHR_materials_unlit": {}}})
        positions = builder.accessor([(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (0.5, 0.5, 0.0), (-0.5, 0.5, 0.0)], "float", "VEC3", target=34962)
        coordinates = builder.accessor([(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)], "float", "VEC2", target=34962, bounds=False)
        indices = builder.accessor([0, 1, 2, 0, 2, 3], "unsignedShort", "SCALAR", target=34963)
        mesh = builder.add("meshes", {"name": "Wall", "primitives": [{"attributes": {"POSITION": positions, "TEXCOORD_0": coordinates}, "indices": indices, "material": material}]})
        builder.add("nodes", {"name": "Wall", "mesh": mesh})
        builder.add("scenes", {"nodes": [0]})
        files["texture-procedural-wall.gltf"] = builder.embedded()

    @staticmethod
    def animation_pointer_file(files: dict) -> None:
        """Adds a sign, a camera, a lamp and a badge with an animation of `KHR_animation_pointer` over one second that raises the sign, hides it by a step, brightens the lamp from 10 to 30 candela, widens the camera from 0.8 to 1.2 radians, turns the red base color of the material blue, slides its texture half a repeat and animates two properties that no clip keys: the selectability of the badge and a factor of an extension of another vendor."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_animation_pointer", "KHR_lights_punctual", "KHR_node_selectability", "KHR_node_visibility", "KHR_texture_transform"]
        builder.document["extensions"] = {"KHR_lights_punctual": {"lights": [{"name": "Bulb", "type": "point", "intensity": 10, "range": 8}]}}
        texture = builder.add("textures", {"source": builder.image(GltfFixtures.checker(8, (255, 255, 255, 255), (200, 200, 200, 255)), "image/png")})
        transform = {"KHR_texture_transform": {"offset": [0.0, 0.0]}}
        material = builder.add("materials", {"name": "Neon", "pbrMetallicRoughness": {"baseColorFactor": [1.0, 0.0, 0.0, 1.0], "baseColorTexture": {"index": texture, "extensions": transform}}})
        mesh = GltfFixtures.add_mesh(builder, GltfFixtures.cube(), material, "unsignedShort")
        builder.add("cameras", {"name": "Lens", "type": "perspective", "perspective": {"yfov": 0.8, "znear": 0.1}})
        builder.add("nodes", {"name": "Sign", "mesh": mesh, "extensions": {"KHR_node_visibility": {"visible": True}}})
        builder.add("nodes", {"name": "Lens", "camera": 0, "translation": [0, 0, 5]})
        builder.add("nodes", {"name": "Lamp", "translation": [0, 3, 0], "extensions": {"KHR_lights_punctual": {"light": 0}}})
        builder.add("nodes", {"name": "Badge", "extensions": {"KHR_node_selectability": {"selectable": True}}})
        builder.add("scenes", {"nodes": [0, 1, 2, 3]})
        times = builder.accessor([0.0, 1.0], "float", "SCALAR")
        keys = [
            ("/nodes/0/translation", builder.accessor([(0.0, 0.0, 0.0), (0.0, 2.0, 0.0)], "float", "VEC3", bounds=False), "LINEAR"),
            ("/nodes/0/extensions/KHR_node_visibility/visible", builder.accessor([1, 0], "unsignedByte", "SCALAR", bounds=False), "STEP"),
            ("/extensions/KHR_lights_punctual/lights/0/intensity", builder.accessor([10.0, 30.0], "float", "SCALAR", bounds=False), "LINEAR"),
            ("/cameras/0/perspective/yfov", builder.accessor([0.8, 1.2], "float", "SCALAR", bounds=False), "LINEAR"),
            ("/materials/0/pbrMetallicRoughness/baseColorFactor", builder.accessor([(1.0, 0.0, 0.0, 1.0), (0.0, 0.0, 1.0, 1.0)], "float", "VEC4", bounds=False), "LINEAR"),
            ("/materials/0/pbrMetallicRoughness/baseColorTexture/extensions/KHR_texture_transform/offset", builder.accessor([(0.0, 0.0), (0.5, 0.0)], "float", "VEC2", bounds=False), "LINEAR"),
            ("/nodes/3/extensions/KHR_node_selectability/selectable", builder.accessor([1, 0], "unsignedByte", "SCALAR", bounds=False), "STEP"),
            ("/materials/0/extensions/VENDOR_materials_glow/glowFactor", builder.accessor([0.0, 1.0], "float", "SCALAR", bounds=False), "LINEAR"),
        ]
        samplers = [{"input": times, "output": output, "interpolation": interpolation} for _, output, interpolation in keys]
        channels = [{"sampler": index, "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": pointer}}}} for index, (pointer, _, _) in enumerate(keys)]
        builder.add("animations", {"name": "Glow", "samplers": samplers, "channels": channels})
        files["animation-pointer.glb"] = builder.glb()

    @staticmethod
    def manifold_file(files: dict) -> None:
        """Adds the cube as a solid of `EXT_mesh_manifold` in two primitives over one set of attributes and one buffer view of indices, its top face of a second material, whose merges join the corners that its faces share into the eight corners of a closed solid."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["EXT_mesh_manifold"]
        sides = builder.add("materials", {"name": "Sides"})
        top = builder.add("materials", {"name": "Top"})
        cube = GltfFixtures.cube()
        positions = builder.accessor(cube["positions"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER)
        normals = builder.accessor(cube["normals"], "float", "VEC3", target=GltfBuilder.ARRAY_BUFFER, bounds=False)
        indices = cube["indices"][:12] + cube["indices"][18:] + cube["indices"][12:18]
        index_view = builder.view(GltfBuilder.pack(indices, "unsignedShort", "SCALAR"), target=GltfBuilder.ELEMENT_ARRAY_BUFFER)
        short = GltfBuilder.COMPONENTS["unsignedShort"][2]
        side_indices = builder.add("accessors", {"bufferView": index_view, "componentType": short, "count": 30, "type": "SCALAR"})
        top_indices = builder.add("accessors", {"bufferView": index_view, "byteOffset": 60, "componentType": short, "count": 6, "type": "SCALAR"})

        # Each corner joins the first vertex at its position, at every place of the indices that names another vertex there.
        first = {}
        for vertex, position in enumerate(cube["positions"]):
            first.setdefault(position, vertex)
        places = [place for place, vertex in enumerate(indices) if first[cube["positions"][vertex]] != vertex]
        values = [first[cube["positions"][indices[place]]] for place in places]
        merge_view = builder.view(GltfBuilder.pack(places, "unsignedShort", "SCALAR") + GltfBuilder.pack(values, "unsignedShort", "SCALAR"))
        merge_indices = builder.add("accessors", {"bufferView": merge_view, "componentType": short, "count": len(places), "type": "SCALAR"})
        merge_values = builder.add("accessors", {"bufferView": merge_view, "byteOffset": 2 * len(places), "componentType": short, "count": len(places), "type": "SCALAR"})
        sparse = {"count": len(places), "indices": {"bufferView": merge_view, "componentType": short}, "values": {"bufferView": merge_view, "byteOffset": 2 * len(places)}}
        solid = builder.add("accessors", {"bufferView": index_view, "componentType": short, "count": len(indices), "type": "SCALAR", "sparse": sparse})

        attributes = {"POSITION": positions, "NORMAL": normals}
        manifold = {"manifoldPrimitive": {"attributes": {"POSITION": positions}, "indices": solid, "mode": 4}, "mergeIndices": merge_indices, "mergeValues": merge_values}
        primitives = [{"attributes": attributes, "indices": side_indices, "material": sides, "mode": 4}, {"attributes": attributes, "indices": top_indices, "material": top, "mode": 4}]
        builder.add("meshes", {"name": "Block", "primitives": primitives, "extensions": {"EXT_mesh_manifold": manifold}})
        builder.add("nodes", {"name": "Block", "mesh": 0})
        builder.add("scenes", {"nodes": [0]})
        files["manifold.glb"] = builder.glb()

    @staticmethod
    def stream(name: str) -> bytes:
        """Returns the bytes of a compressed stream of the cube in `engine/tests/data/gltf/streams`, which the encoders of meshoptimizer and Draco made from `GltfFixtures.cube`."""
        return (Repository.ENGINE / "tests" / "data" / "gltf" / "streams" / name).read_bytes()

    @staticmethod
    def compressed_view(builder: GltfBuilder, extension: str, stream: bytes, target: tuple[int, int], layout: tuple[int, int, str, str], kind: int) -> int:
        """Appends a buffer view of `target`, a fallback buffer and an offset in it, whose bytes decode from a stream of meshoptimizer in the binary chunk, with the stride, the count, the mode and the filter of `layout`."""
        stride, count, mode, filter_name = layout
        # The stream takes its place in the binary chunk as a buffer view would, though only the extension names it.
        source = builder.view(stream)
        compressed = builder.document["bufferViews"].pop(source)
        description = {"buffer": 0, "byteOffset": compressed["byteOffset"], "byteLength": compressed["byteLength"], "byteStride": stride, "count": count, "mode": mode}
        if filter_name != "NONE":
            description["filter"] = filter_name
        view = {"buffer": target[0], "byteOffset": target[1], "byteLength": stride * count, "target": kind, "extensions": {extension: description}}
        if kind == GltfBuilder.ARRAY_BUFFER:
            view["byteStride"] = stride
        return builder.add("bufferViews", view)

    @staticmethod
    def meshopt_file(files: dict) -> None:
        """Adds the cube whose buffer views decode from streams of `EXT_meshopt_compression` into a fallback buffer: its positions in version 0 of the vertex codec, its normals as signed bytes through the octahedral filter, which `KHR_mesh_quantization` lets a normal hold, its texture coordinates as normalized unsigned shorts and its indices through the codec of triangles."""
        builder = GltfBuilder()
        extensions = ["EXT_meshopt_compression", "KHR_mesh_quantization"]
        builder.document["extensionsUsed"] = extensions
        builder.document["extensionsRequired"] = extensions
        cube = GltfFixtures.cube()
        fallback = builder.fallback(288 + 96 + 96 + 72, "EXT_meshopt_compression")
        vertices = GltfBuilder.ARRAY_BUFFER
        positions = GltfFixtures.compressed_view(builder, "EXT_meshopt_compression", GltfFixtures.stream("cube-positions-v0.meshopt"), (fallback, 0), (12, 24, "ATTRIBUTES", "NONE"), vertices)
        normals = GltfFixtures.compressed_view(
            builder, "EXT_meshopt_compression", GltfFixtures.stream("cube-normals-octahedral.meshopt"), (fallback, 288), (4, 24, "ATTRIBUTES", "OCTAHEDRAL"), vertices
        )
        texcoords = GltfFixtures.compressed_view(builder, "EXT_meshopt_compression", GltfFixtures.stream("cube-texcoords.meshopt"), (fallback, 384), (4, 24, "ATTRIBUTES", "NONE"), vertices)
        indices = GltfFixtures.compressed_view(
            builder, "EXT_meshopt_compression", GltfFixtures.stream("cube-triangles.meshopt"), (fallback, 480), (2, 36, "TRIANGLES", "NONE"), GltfBuilder.ELEMENT_ARRAY_BUFFER
        )
        attributes = {
            "POSITION": builder.accessor(cube["positions"], "float", "VEC3", view=positions),
            "NORMAL": builder.accessor(cube["normals"], "byte", "VEC3", normalized=True, bounds=False, view=normals),
            "TEXCOORD_0": builder.accessor(cube["uvs"], "unsignedShort", "VEC2", normalized=True, bounds=False, view=texcoords),
        }
        primitive = {"attributes": attributes, "indices": builder.accessor(cube["indices"], "unsignedShort", "SCALAR", view=indices)}
        builder.add("nodes", {"mesh": builder.add("meshes", {"primitives": [primitive]})})
        builder.add("scenes", {"nodes": [0]})
        files["mesh-meshopt.glb"] = builder.glb()

    @staticmethod
    def meshopt_version_file(files: dict) -> None:
        """Adds the cube whose buffer views decode from streams of `KHR_meshopt_compression`: its positions in version 1 of the vertex codec, its colors, the normals turned into colors, through the color filter, and its indices through the codec of index sequences."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_meshopt_compression"]
        builder.document["extensionsRequired"] = ["KHR_meshopt_compression"]
        cube = GltfFixtures.cube()
        fallback = builder.fallback(288 + 96 + 72, "KHR_meshopt_compression")
        vertices = GltfBuilder.ARRAY_BUFFER
        positions = GltfFixtures.compressed_view(builder, "KHR_meshopt_compression", GltfFixtures.stream("cube-positions-v1.meshopt"), (fallback, 0), (12, 24, "ATTRIBUTES", "NONE"), vertices)
        colors = GltfFixtures.compressed_view(builder, "KHR_meshopt_compression", GltfFixtures.stream("cube-colors.meshopt"), (fallback, 288), (4, 24, "ATTRIBUTES", "COLOR"), vertices)
        indices = GltfFixtures.compressed_view(
            builder, "KHR_meshopt_compression", GltfFixtures.stream("cube-indices.meshopt"), (fallback, 384), (2, 36, "INDICES", "NONE"), GltfBuilder.ELEMENT_ARRAY_BUFFER
        )
        attributes = {
            "POSITION": builder.accessor(cube["positions"], "float", "VEC3", view=positions),
            "COLOR_0": builder.add("accessors", {"bufferView": colors, "componentType": 5121, "normalized": True, "count": 24, "type": "VEC4"}),
        }
        primitive = {"attributes": attributes, "indices": builder.accessor(cube["indices"], "unsignedShort", "SCALAR", view=indices)}
        builder.add("nodes", {"mesh": builder.add("meshes", {"primitives": [primitive]})})
        builder.add("scenes", {"nodes": [0]})
        files["mesh-meshopt-khr.glb"] = builder.glb()

    @staticmethod
    def draco_file(files: dict) -> None:
        """Adds the cube whose positions, texture coordinates, normals and indices decode from the Draco data of `KHR_draco_mesh_compression`, with the ids 0, 1 and 2 that the encoder of Draco gave its attributes, and accessors without buffer views."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_draco_mesh_compression"]
        builder.document["extensionsRequired"] = ["KHR_draco_mesh_compression"]
        data = builder.view(GltfFixtures.stream("cube.drc"))
        attributes = {
            "POSITION": builder.add("accessors", {"componentType": 5126, "count": 24, "type": "VEC3", "min": [-0.5, -0.5, -0.5], "max": [0.5, 0.5, 0.5]}),
            "NORMAL": builder.add("accessors", {"componentType": 5126, "count": 24, "type": "VEC3"}),
            "TEXCOORD_0": builder.add("accessors", {"componentType": 5126, "count": 24, "type": "VEC2"}),
        }
        indices = builder.add("accessors", {"componentType": 5123, "count": 36, "type": "SCALAR"})
        draco = {"bufferView": data, "attributes": {"POSITION": 0, "TEXCOORD_0": 1, "NORMAL": 2}}
        primitive = {"attributes": attributes, "indices": indices, "extensions": {"KHR_draco_mesh_compression": draco}}
        builder.add("nodes", {"mesh": builder.add("meshes", {"primitives": [primitive]})})
        builder.add("scenes", {"nodes": [0]})
        files["mesh-draco.glb"] = builder.glb()

    @staticmethod
    def quantized_file(files: dict) -> None:
        """Adds the cube with the attributes that `KHR_mesh_quantization` allows: positions as shorts that are not normalized, twice the size of the cube with a node that scales them by one half, normals and tangents as normalized signed bytes and texture coordinates as unsigned bytes that are not normalized, each vertex on a boundary of four bytes."""
        builder = GltfBuilder()
        builder.document["extensionsUsed"] = ["KHR_mesh_quantization"]
        builder.document["extensionsRequired"] = ["KHR_mesh_quantization"]
        cube = GltfFixtures.cube()
        vertices = GltfBuilder.ARRAY_BUFFER
        positions = [tuple(round(2 * value) for value in point) for point in cube["positions"]]
        normals = [tuple(round(127 * value) for value in normal) for normal in cube["normals"]]
        tangents = [tuple(round(127 * value) for value in tangent) for tangent in cube["tangents"]]
        texcoords = [tuple(round(value) for value in uv) for uv in cube["uvs"]]
        position_view = builder.view(b"".join(struct.pack("<3hxx", *point) for point in positions), stride=8, target=vertices)
        normal_view = builder.view(b"".join(struct.pack("<3bx", *normal) for normal in normals), stride=4, target=vertices)
        texcoord_view = builder.view(b"".join(struct.pack("<2Bxx", *uv) for uv in texcoords), stride=4, target=vertices)
        attributes = {
            "POSITION": builder.accessor(positions, "short", "VEC3", view=position_view),
            "NORMAL": builder.accessor(normals, "byte", "VEC3", normalized=True, bounds=False, view=normal_view),
            "TANGENT": builder.accessor(tangents, "byte", "VEC4", normalized=True, target=vertices, bounds=False),
            "TEXCOORD_0": builder.accessor(texcoords, "unsignedByte", "VEC2", bounds=False, view=texcoord_view),
        }
        primitive = {"attributes": attributes, "indices": builder.accessor(cube["indices"], "unsignedShort", "SCALAR", target=GltfBuilder.ELEMENT_ARRAY_BUFFER)}
        builder.add("nodes", {"mesh": builder.add("meshes", {"primitives": [primitive]}), "scale": [0.5, 0.5, 0.5]})
        builder.add("scenes", {"nodes": [0]})
        files["mesh-quantized.glb"] = builder.glb()

    @staticmethod
    def invalid_files(files: dict) -> None:
        """Adds the broken files that the reader must refuse, each with the one mistake its name says."""
        cube = GltfFixtures.textured_cube().glb()
        files["invalid/truncated.glb"] = cube[: len(cube) // 2]
        files["invalid/wrong-magic.glb"] = b"glTX" + cube[4:]
        files["invalid/wrong-length.glb"] = cube[:8] + struct.pack("<I", len(cube) + 4) + cube[12:]
        base = json.loads(GltfFixtures.textured_cube().embedded())
        files["invalid/corrupt-json.gltf"] = GltfBuilder.text(base)[:-20] + b"]\n"

        # Each of these copies of the cube changes the fields of the first entry of one section.
        variants = (
            ("accessor-outside-buffer.gltf", "accessors", {"byteOffset": 4096}),
            ("uri-parent.gltf", "buffers", {"uri": "../../outside.bin"}),
            ("uri-absolute.gltf", "buffers", {"uri": "/etc/cube.bin"}),
            ("uri-network.gltf", "buffers", {"uri": "https://example.com/cube.bin"}),
            ("invalid-base64.gltf", "buffers", {"uri": "data:application/octet-stream;base64,AAAA*AAA"}),
        )
        for name, section, change in variants:
            document = json.loads(json.dumps(base))
            document[section][0].update(change)
            files["invalid/" + name] = GltfBuilder.text(document)
        files["invalid/data-uri-too-large.gltf"] = GltfBuilder.text(base)

        duplicate = json.loads(json.dumps(base))
        builder = GltfBuilder()
        builder.binary = bytearray(base64.b64decode(duplicate["buffers"][0]["uri"].split(",", 1)[1]))
        builder.document = duplicate
        indices = builder.view(struct.pack("<2B", 1, 1))
        values = builder.view(struct.pack("<6f", 0, 0, 0, 0, 0, 0))
        builder.add(
            "accessors", {"componentType": 5126, "count": 4, "type": "VEC3", "sparse": {"count": 2, "indices": {"bufferView": indices, "componentType": 5121}, "values": {"bufferView": values}}}
        )
        del duplicate["buffers"]
        files["invalid/duplicate-sparse-index.gltf"] = builder.embedded()

    @staticmethod
    def write() -> dict:
        files = {}
        files["cube.glb"] = GltfFixtures.textured_cube().glb()
        GltfFixtures.separate_cube(files)
        GltfFixtures.embedded_cube(files)
        GltfFixtures.cylinder_file(files)
        GltfFixtures.icosphere_file(files)
        GltfFixtures.hierarchy_file(files)
        files["character.glb"] = GltfFixtures.character(False).glb()
        files["character-morph.glb"] = GltfFixtures.character(True).glb()
        GltfFixtures.morph_file(files)
        GltfFixtures.flat_skin_files(files)
        GltfFixtures.duplicate_target_names_file(files)
        GltfFixtures.camera_file(files)
        GltfFixtures.material_grid_file(files)
        GltfFixtures.textured_materials_file(files)
        GltfFixtures.primitive_modes_file(files)
        GltfFixtures.scaled_nodes_file(files)
        GltfFixtures.physics_file(files)
        GltfFixtures.accessor_types_file(files)
        GltfFixtures.interleaved_file(files)
        GltfFixtures.samplers_file(files)
        GltfFixtures.webp_file(files)
        GltfFixtures.basisu_file(files)
        GltfFixtures.transmission_file(files)
        GltfFixtures.transmission_mask_file(files)
        GltfFixtures.retroreflection_file(files)
        GltfFixtures.material_variants_file(files)
        GltfFixtures.node_metadata_file(files)
        GltfFixtures.float64_file(files)
        GltfFixtures.instancing_file(files)
        GltfFixtures.lod_file(files)
        GltfFixtures.skinned_lod_file(files)
        GltfFixtures.image_light_file(files)
        GltfFixtures.light_profile_files(files)
        GltfFixtures.video_file(files)
        GltfFixtures.audio_graph_file(files)
        GltfFixtures.procedural_file(files)
        GltfFixtures.procedural_wall_file(files)
        GltfFixtures.animation_pointer_file(files)
        GltfFixtures.manifold_file(files)
        GltfFixtures.meshopt_file(files)
        GltfFixtures.meshopt_version_file(files)
        GltfFixtures.draco_file(files)
        GltfFixtures.quantized_file(files)
        GltfFixtures.invalid_files(files)
        return files

    @staticmethod
    def differences() -> list[str]:
        """Returns the files that are missing, differ from what the tool writes or are not its own."""
        files = GltfFixtures.write()
        found = {str(path.relative_to(GltfFixtures.FOLDER)) for path in GltfFixtures.FOLDER.rglob("*") if path.is_file()} if GltfFixtures.FOLDER.exists() else set()
        wrong = [name for name, data in files.items() if not (GltfFixtures.FOLDER / name).exists() or (GltfFixtures.FOLDER / name).read_bytes() != data]
        return sorted(wrong + sorted(found - set(files)))

    @staticmethod
    def main() -> None:
        if sys.argv[1:] == ["--check"]:
            wrong = GltfFixtures.differences()
            for name in wrong:
                print(f"The test file `{name}` differs from what `haylen_art.gltf_fixtures` writes, so run it again.")
            if wrong:
                sys.exit(1)
            print("Every glTF test file is the one the tool writes.")
            return
        for name, data in GltfFixtures.write().items():
            path = GltfFixtures.FOLDER / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        print(f"Wrote the glTF test files in `{GltfFixtures.FOLDER.relative_to(Repository.ROOT)}`.")


if __name__ == "__main__":
    GltfFixtures.main()
