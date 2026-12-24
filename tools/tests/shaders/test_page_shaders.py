import json
import re
import struct
from compression import zstd
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.shaders.page_shaders import PageShaders
from haylen.shaders.shader_package_code import ShaderPackageCode


class PageShadersTest:
    """The files of the shader packages of 3D that a page downloads for a project that brings none: the index answers for every package before its code arrives and names where the ranges of each package lie, and the files hold the code of one graphics API alone."""

    @staticmethod
    def text(value: str) -> bytes:
        return struct.pack("<H", len(value)) + value.encode()

    @staticmethod
    def package(name: str, code: str, chunk: int = 0, dictionary: int = 1) -> bytes:
        """A package as the compiler writes it up to its sources: a feature and a property with a range, the code of both languages of the web, and a dictionary that the code of WebGPU needs."""
        text = PageShadersTest.text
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

    @staticmethod
    def write(folder: Path, packages: dict[str, bytes], api: str = "webGpu") -> Path:
        source = folder / "packages"
        source.mkdir()
        for name, content in packages.items():
            (source / f"{name}.shader").write_bytes(content)
        player = folder / "player"
        player.mkdir()
        PageShaders.write(source, api, player)
        return player

    @staticmethod
    def index(player: Path, api: str) -> tuple[dict, bytes]:
        content = (player / "haylen-shaders" / f"{api}.index").read_bytes()
        length = struct.unpack_from("<I", content)[0]
        return json.loads(content[4 : 4 + length])["packages"], content[4 + length :]

    @pytest.mark.parametrize(("api", "kept", "left"), [("webGpu", (b"dictionary of", b"wgsl "), b"glsl "), ("webGl2", (b"glsl ",), b"wgsl ")])
    def test_the_index_leads_to_the_head_and_to_the_code_of_the_graphics_api_alone(self, tmp_path: Path, api: str, kept: tuple[bytes, ...], left: bytes):
        packages = {name: PageShadersTest.package(name, name) for name in ("bloom3d", "mesh3d", "water3d")}
        player = PageShadersTest.write(tmp_path, packages, api)

        index, heads = PageShadersTest.index(player, api)
        for name, package in packages.items():
            entry = index[name]
            code = (player / entry["file"]).read_bytes()[entry["offset"] :]
            held = b""
            for start, size in entry["ranges"]:
                assert code[len(held) : len(held) + size] == package[start : start + size]
                held += package[start : start + size]
            assert all(part + name.encode() in held or part in held for part in kept)
            assert left not in held
            assert entry["size"] == len(package)
            assert package.startswith(heads[entry["headOffset"] : entry["headOffset"] + entry["headSize"]])

        head = ShaderPackageCode("bloom3d", packages["bloom3d"]).head
        assert index["bloom3d"]["headSize"] == head
        assert index["mesh3d"]["headSize"] == 0
        assert index["mesh3d"]["ranges"][0][0] == 0
        assert index["bloom3d"]["file"] == index["mesh3d"]["file"] == f"haylen-shaders/{api}.shaders"
        assert index["water3d"]["file"] == f"haylen-shaders/{api}-water3d.shaders"

    def test_a_file_takes_another_version_with_another_content(self, tmp_path: Path):
        versions = set()
        for code in ("one", "two"):
            folder = tmp_path / code
            folder.mkdir()
            index, _ = PageShadersTest.index(PageShadersTest.write(folder, {"bloom3d": PageShadersTest.package("bloom3d", code)}), "webGpu")
            versions.add(index["bloom3d"]["version"])
        assert len(versions) == 2

    @pytest.mark.parametrize("damage", [lambda package: b"short", lambda package: package[:-1], lambda package: package[:20] + b"x" * 40 + package[60:]])
    def test_refuses_a_damaged_package(self, tmp_path: Path, damage):
        with pytest.raises(BuildError, match="haylen sdk build --target web"):
            PageShadersTest.write(tmp_path, {"bloom3d": damage(PageShadersTest.package("bloom3d", "bloom"))})

    @pytest.mark.parametrize("past", [{"chunk": 2}, {"dictionary": 2}])
    def test_refuses_a_package_that_names_a_part_past_its_lists(self, tmp_path: Path, past: dict[str, int]):
        with pytest.raises(BuildError, match="haylen sdk build --target web"):
            PageShadersTest.write(tmp_path, {"bloom3d": PageShadersTest.package("bloom3d", "bloom", **past)})

    def test_every_surface_shader_of_the_engine_downloads_on_its_own(self):
        header = (Repository.ENGINE / "include" / "haylen" / "3d" / "graphics" / "Shaders3D.hpp").read_text(encoding="utf-8")
        surfaces = header.split("kSurfaces{{", 1)[1].split("}};", 1)[0]
        assert set(re.findall(r'\{"\w+", "(\w+)"\}', surfaces)) == PageShaders.SURFACES

    def test_reads_the_packages_of_the_version_that_the_engine_reads(self):
        header = (Repository.ENGINE / "src" / "graphics" / "ShaderPackage.hpp").read_text(encoding="utf-8")
        assert re.search(r"kVersion = (\d+);", header).group(1) == str(ShaderPackageCode.VERSION)
