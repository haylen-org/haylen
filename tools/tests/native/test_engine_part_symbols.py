from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.native.engine_part_symbols import EnginePartSymbols


class EnginePartSymbolsTest:
    """A prebuilt engine part ships only when its binary keeps the rules that let it join any app: no LLVM bitcode, the entry as its only global symbol or, on the web, every other one in the namespace of the plugin, and no need of the C++ API of the engine or of the Lua C API."""

    @staticmethod
    def archive(members: list[tuple[str, bytes]]) -> bytes:
        """A static library in the common format, with BSD long names for the names longer than its header holds."""
        data = bytearray(EnginePartSymbols.ARCHIVE)
        for name, body in members:
            if len(name) > 15:
                body = name.encode() + body
                name = f"#1/{len(name.encode())}"
            else:
                name += "/"
            data += f"{name:<16}{0:<12}{0:<6}{0:<6}{644:<8}{len(body):<10}`\n".encode()
            data += body
            if len(body) % 2:
                data += b"\n"
        return bytes(data)

    def test_reads_the_symbols_of_nm_without_the_headers_of_the_members_and_the_underscore_of_mach_o(self):
        output = "libhaylen-plugin-maps.a[maps.o]:\n_haylen_plugin_maps T 0 10\n__ZN4maps4ViewC1Ev T 20 8\n_malloc U\n"

        symbols = EnginePartSymbols.parse(output, underscored=True)

        assert [(symbol.name, symbol.kind) for symbol in symbols] == [("haylen_plugin_maps", "T"), ("_ZN4maps4ViewC1Ev", "T"), ("malloc", "U")]

    def test_tells_the_names_of_a_namespace_with_their_vtables_type_info_and_static_locals(self):
        assert EnginePartSymbols.in_namespace("_ZN4maps4View4drawEv", "maps")
        assert EnginePartSymbols.in_namespace("_ZTVN4maps4ViewE", "maps")
        assert EnginePartSymbols.in_namespace("_ZTSN4maps4ViewE", "maps")
        assert EnginePartSymbols.in_namespace("_ZZN4maps4View4drawEvE5cache", "maps")
        assert EnginePartSymbols.in_namespace("_ZNK4maps4View4sizeEv", "maps")
        assert not EnginePartSymbols.in_namespace("_ZN7mapsold4ViewC1Ev", "maps")
        assert not EnginePartSymbols.in_namespace("_ZN3fmt6formatEv", "maps")
        assert not EnginePartSymbols.in_namespace("maps_view", "maps")

    def test_names_every_global_symbol_besides_the_entry_and_every_need_of_the_engine_or_lua(self):
        symbols = EnginePartSymbols.parse(
            "haylen_plugin_maps T\nzstd_compress T\ncache D\n_ZN6haylen4core6Engine5frameEv U\n_ZN4varn3log3Log4infoEv U\nlua_pushnumber U\nluaL_checknumber U\nmemcpy U\nweak_helper W\n"
        )

        problems = EnginePartSymbols.problems(symbols, ("haylen_plugin_maps",))

        named = ("zstd_compress", "cache", "_ZN6haylen4core6Engine5frameEv", "_ZN4varn3log3Log4infoEv", "lua_pushnumber", "luaL_checknumber")
        assert len(problems) == len(named)
        assert all(f'"{name}"' in problem for name, problem in zip(named, problems, strict=True))

    def test_on_the_web_every_global_symbol_carries_the_namespace_of_the_plugin(self):
        own = "haylen_plugin_camera_scanner T\n_ZN21camera_scanner_plugin6Reader4readEv T\ncamera_scanner_plugin_inflate T\n_ZN5ShapeD2Ev W\n"
        entries, namespace = ("haylen_plugin_camera_scanner",), EnginePartSymbols.namespace("camera-scanner")
        assert EnginePartSymbols.problems(EnginePartSymbols.parse(own), entries, namespace=namespace) == []

        problems = EnginePartSymbols.problems(EnginePartSymbols.parse(own + "inflate T\ninflateEnd T\n_ZN4zstd8compressEv T\n"), entries, namespace=namespace)

        assert problems == [
            'It defines "inflate" and 2 more global symbols outside the namespace "camera_scanner_plugin" of the plugin, and a page links every library into one program, where another library may define the same name. Compile the library that defines it with the prefix "camera_scanner_plugin_" in front of its C names, or put its C++ code into the namespace "camera_scanner_plugin".'
        ]

    def test_a_binary_without_the_entry_fails(self, tmp_path: Path):
        with pytest.raises(BuildError, match='does not define the entry "haylen_plugin_maps"'):
            EnginePartSymbols.check("static library", tmp_path / "libmaps.a", EnginePartSymbols.parse("other T\n"), ("haylen_plugin_maps",))

    def test_a_shared_library_exports_the_entry_alone(self, tmp_path: Path):
        EnginePartSymbols.check_exports("DLL", tmp_path / "maps.dll", ["haylen_plugin_maps", "haylen_plugin_maps_process"], ("haylen_plugin_maps", "haylen_plugin_maps_process"))

        with pytest.raises(BuildError, match='exports "helper" besides its entries'):
            EnginePartSymbols.check_exports("DLL", tmp_path / "maps.dll", ["haylen_plugin_maps", "helper"], ("haylen_plugin_maps",))
        with pytest.raises(BuildError, match='does not export the entry "haylen_plugin_maps"'):
            EnginePartSymbols.check_exports("DLL", tmp_path / "maps.dll", [], ("haylen_plugin_maps",))

    def test_finds_the_members_of_llvm_bitcode_by_short_and_long_names(self, tmp_path: Path):
        archive = tmp_path / "libmaps.a"
        archive.write_bytes(EnginePartSymbolsTest.archive([("view.o", b"\xcf\xfa\xed\xfe..."), ("a-very-long-member-name.o", b"BC\xc0\xde..."), ("wrapped.o", b"\xde\xc0\x17\x0b.")]))

        assert EnginePartSymbols.bitcode_members(archive) == ["a-very-long-member-name.o", "wrapped.o"]
        with pytest.raises(BuildError, match="objects of LLVM bitcode"):
            EnginePartSymbols.check_bitcode("static library", archive)
