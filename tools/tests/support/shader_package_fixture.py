import struct
from compression import zstd

from haylen.shaders.shader_package_code import ShaderPackageCode


class ShaderPackageFixture:
    """Shader packages of the tests, as the shader compiler writes them up to their sources."""

    @staticmethod
    def text(value: str) -> bytes:
        return struct.pack("<H", len(value)) + value.encode()

    @staticmethod
    def package(name: str, code: str, chunk: int = 0, dictionary: int = 1) -> bytes:
        """A package as the compiler writes it up to its sources: a feature and a property with a range, the code of both languages of the web, and a dictionary that the code of WebGPU needs."""
        text = ShaderPackageFixture.text
        feature = text("fog") + struct.pack("<B", 1) + text("FOG") + text("fog_on")
        ranged = text("speed") + struct.pack("<B2fB", ShaderPackageCode.RANGE, 0.0, 1.0, 1) + text("fast") + text("m") + text("Motion")
        parts = [f"dictionary of {code}".encode(), f"wgsl {code}".encode(), f"glsl {code}".encode()]
        places = [struct.pack("<3I", sum(len(part) for part in parts[:place]), len(part), 1000) for place, part in enumerate(parts)]
        languages = ShaderPackageCode.LANGUAGES
        index = text(name) + struct.pack("<B", 1) + feature + struct.pack("<H", 1) + ranged + struct.pack("<QB", 0, 0) + struct.pack("<3B", 2, languages["glsl300es"], languages["wgsl"])
        index += struct.pack("<B", 1) + places[0] + struct.pack("<I", 2) + places[1] + struct.pack("<B", dictionary) + places[2] + b"\x00"
        index += struct.pack("<I", 2) + struct.pack("<B4I", languages["wgsl"], chunk, 0, 8, 0) + struct.pack("<B4I", languages["glsl300es"], 1, 0, 8, 0)
        packed = zstd.compress(index)
        return ShaderPackageCode.HEADER.pack(ShaderPackageCode.MAGIC, ShaderPackageCode.VERSION, len(packed), len(index)) + packed + b"".join(parts)
