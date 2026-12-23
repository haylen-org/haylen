"""Writes `cottage.spz`, the cottage of `cottage.glb` as a cloud of gaussian splats, into `content/models-3d/`.

Each splat is a flat ellipse on a surface of the cottage, spread over its triangles by their area, in the color of the material there under a soft sun from the front left, which the splats keep as a capture of a real place keeps its light. The windows glint toward an eye on their right and grow darker toward one on their left, through the spherical harmonics of degree 1. The file is of version 3 of the compressed format SPZ. Run it from the repository after `write-models.py` with `uv run samples/tests/tools/models-3d/write-splats.py`. The same run always writes the same splats.
"""

import gzip
import json
import math
import struct
from pathlib import Path

from haylen_art.png_image import Image


class SplatFiles:
    """Samples the surfaces of the cottage and writes them as compressed splats."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "models-3d"
    COUNT = 20000
    # The steps of the additive sequence that spreads places evenly over a square.
    STEPS = (0.7548776662, 0.5698402910)
    # The direction toward the sun that lights the cottage, and the share of the light that comes from the sky.
    SUN = (-0.45, 0.72, 0.53)
    SKY = 0.62
    # The direction from the eye that sees the windows at their brightest.
    GLINT = (-0.8, -0.25, -0.55)
    # The value of the spherical harmonic of degree 0 and the factor of those of degree 1.
    FIRST_HARMONIC = 0.28209479
    SECOND_HARMONIC = 0.48860251
    FRACTIONAL_BITS = 12

    @staticmethod
    def read_model(path: Path) -> tuple:
        """Returns the JSON document and the buffer of a GLB file."""
        data = path.read_bytes()
        length = struct.unpack_from("<I", data, 12)[0]
        return json.loads(data[20 : 20 + length]), data[28 + length :]

    @staticmethod
    def read_accessor(document: dict, binary: bytes, index: int) -> list:
        """Returns the values of an accessor of floats or indices without gaps between them, each a tuple."""
        accessor = document["accessors"][index]
        view = document["bufferViews"][accessor["bufferView"]]
        letter = {5126: "f", 5123: "H", 5125: "I"}[accessor["componentType"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[accessor["type"]]
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        size = struct.calcsize(f"<{width}{letter}") * accessor["count"]
        return list(struct.iter_unpack(f"<{width}{letter}", binary[start : start + size]))

    @staticmethod
    def triangles(document: dict, binary: bytes) -> list:
        """Returns the triangles that a person may see, each with its corners, their normals and texture coordinates, its material and its area."""
        found = []
        for node in document["nodes"]:
            if "mesh" not in node:
                continue
            offset = node.get("translation", (0, 0, 0))
            for primitive in document["meshes"][node["mesh"]]["primitives"]:
                read = {name: SplatFiles.read_accessor(document, binary, index) for name, index in primitive["attributes"].items()}
                indices = [value[0] for value in SplatFiles.read_accessor(document, binary, primitive["indices"])]
                for start in range(0, len(indices), 3):
                    corners = indices[start : start + 3]
                    points = [tuple(read["POSITION"][corner][axis] + offset[axis] for axis in range(3)) for corner in corners]
                    normals = [read["NORMAL"][corner] for corner in corners]
                    if all(normal[1] < -0.9 for normal in normals):
                        continue
                    sides = [tuple(points[corner][axis] - points[0][axis] for axis in range(3)) for corner in (1, 2)]
                    area = 0.5 * math.sqrt(sum(value * value for value in SplatFiles.cross(*sides)))
                    found.append({"points": points, "normals": normals, "uvs": [read["TEXCOORD_0"][corner] for corner in corners], "material": primitive["material"], "area": area})
        return found

    @staticmethod
    def cross(a: tuple, b: tuple) -> tuple:
        return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])

    @staticmethod
    def dot(a: tuple, b: tuple) -> float:
        return sum(x * y for x, y in zip(a, b, strict=True))

    @staticmethod
    def normalize(vector: tuple) -> tuple:
        length = math.sqrt(SplatFiles.dot(vector, vector))
        return tuple(value / length for value in vector)

    @staticmethod
    def blend(values: list, shares: tuple) -> tuple:
        return tuple(sum(value[axis] * share for value, share in zip(values, shares, strict=True)) for axis in range(len(values[0])))

    @staticmethod
    def encode_srgb(value: float) -> float:
        return value * 12.92 if value <= 0.0031308 else 1.055 * value ** (1 / 2.4) - 0.055

    @staticmethod
    def base_color(material: dict, uv: tuple, roof: Image) -> tuple:
        """Returns the base color of a material in linear light, times the pixel of the roof tiles for a material with a texture."""
        surface = material["pbrMetallicRoughness"]
        color = surface["baseColorFactor"][:3]
        if "baseColorTexture" not in surface:
            return tuple(color)
        x, y = (int(uv[axis] % 1 * size) for axis, size in enumerate((roof.width, roof.height)))
        start = (y * roof.width + x) * 4
        return tuple(factor * (roof.pixels[start + channel] / 255) ** 2.2 for channel, factor in enumerate(color))

    @staticmethod
    def splat(triangle: dict, material: dict, roof: Image, place: int) -> dict:
        """Returns the splat of a place of the sequence in a triangle, flat on its surface."""
        across, along = (step * (place + 1) % 1 for step in SplatFiles.STEPS)
        if across + along > 1:
            across, along = 1 - across, 1 - along
        shares = (1 - across - along, across, along)
        normal = SplatFiles.normalize(SplatFiles.blend(triangle["normals"], shares))
        light = SplatFiles.SKY + (1 - SplatFiles.SKY) * 1.6 * max(0.0, SplatFiles.dot(normal, SplatFiles.normalize(SplatFiles.SUN)))
        base = SplatFiles.base_color(material, SplatFiles.blend(triangle["uvs"], shares), roof)
        color = tuple(min(1.0, SplatFiles.encode_srgb(value * light)) for value in base)

        # The harmonics of degree 1 add the share that the direction from the eye to the splat has along the one of the glint.
        shine = 0.35 if material["name"] == "Window" else 0.0
        glint = SplatFiles.normalize(SplatFiles.GLINT)
        slope = shine / SplatFiles.SECOND_HARMONIC
        return {
            "position": SplatFiles.blend(triangle["points"], shares),
            "normal": normal,
            "color": color,
            "harmonics": (-glint[1] * slope, glint[2] * slope, -glint[0] * slope),
        }

    @staticmethod
    def pack_rotation(normal: tuple) -> bytes:
        """Returns the shortest turn that takes `z` to the normal, as the three smallest numbers of its quaternion with a sign and nine bits each."""
        quaternion = (1.0, 0.0, 0.0, 0.0) if normal[2] < -0.9999 else SplatFiles.normalize((-normal[1], normal[0], 0.0, 1 + normal[2]))
        largest = max(range(4), key=lambda index: abs(quaternion[index]))
        sign = -1 if quaternion[largest] < 0 else 1
        bits = largest
        for index, value in enumerate(quaternion):
            if index != largest:
                share = min(511, round(abs(value) * math.sqrt(2) * 511))
                bits = bits << 10 | (512 if value * sign < 0 else 0) | share
        return struct.pack("<I", bits)

    @staticmethod
    def byte(value: float) -> int:
        return max(0, min(255, round(value)))

    @staticmethod
    def spz(splats: list, scale: tuple) -> bytes:
        """Returns the splats as a file of SPZ, whose values of one kind lie together in one stream of gzip."""
        one = 1 << SplatFiles.FRACTIONAL_BITS
        plain = bytearray(struct.pack("<4sIIBBBB", b"NGSP", 3, len(splats), 1, SplatFiles.FRACTIONAL_BITS, 0, 0))
        for splat in splats:
            for value in splat["position"]:
                plain += struct.pack("<i", round(value * one))[:3]
        plain += bytes([242] * len(splats))
        for splat in splats:
            plain += bytes(SplatFiles.byte(((value - 0.5) / SplatFiles.FIRST_HARMONIC * 0.15 + 0.5) * 255) for value in splat["color"])
        plain += bytes(SplatFiles.byte((math.log(value) + 10) * 16) for value in scale) * len(splats)
        for splat in splats:
            plain += SplatFiles.pack_rotation(splat["normal"])
        for splat in splats:
            for value in splat["harmonics"]:
                plain += bytes([SplatFiles.byte(value * 128 + 128)] * 3)
        return gzip.compress(bytes(plain), 9, mtime=0)

    @staticmethod
    def main() -> None:
        document, binary = SplatFiles.read_model(SplatFiles.CONTENT / "cottage.glb")
        roof = Image.read(SplatFiles.CONTENT / "cottage" / "roof-tiles.png")
        triangles = SplatFiles.triangles(document, binary)
        density = SplatFiles.COUNT / sum(triangle["area"] for triangle in triangles)
        splats = []
        due = 0.0
        for triangle in triangles:
            due += triangle["area"] * density
            while len(splats) < round(due):
                splats.append(SplatFiles.splat(triangle, document["materials"][triangle["material"]], roof, len(splats)))

        # Each splat reaches a little past its neighbors, so the surfaces close, and is thin across its surface.
        spread = 0.7 / math.sqrt(density)
        path = SplatFiles.CONTENT / "cottage.spz"
        path.write_bytes(SplatFiles.spz(splats, (spread, spread, 0.004)))
        print(f"Wrote {len(splats)} splats in `{path}`.")


if __name__ == "__main__":
    SplatFiles.main()
