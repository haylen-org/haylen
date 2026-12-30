import importlib.util
import struct
import sys
from pathlib import Path

import pytest

from haylen.core.repository import Repository


class CompilerCacheTest:
    """The comparison that ends the builds of the Linux jobs, on objects as Clang and GCC write them, cut to what names their source."""

    SCRIPT = Repository.ROOT / ".github" / "actions" / "compiler-cache" / "objects.py"

    @staticmethod
    def elf(source: str) -> bytes:
        """A 64-bit object with the symbol of its source behind the empty one, in the sections of the symbols and of their names."""
        names = b"\0" + source.encode() + b"\0"
        symbols = bytes(24) + struct.pack("<IBBHQQ", 1, 4, 0, 0xFFF1, 0, 0)
        table = 64 + len(symbols) + len(names)
        header = b"\x7fELF\x02\x01\x01" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 1, 62, 1, 0, 0, table, 0, 64, 0, 0, 64, 3, 2)
        sections = bytes(64)
        sections += struct.pack("<IIQQQQIIQQ", 0, 2, 0, 0, 64, len(symbols), 2, 1, 8, 24)
        sections += struct.pack("<IIQQQQIIQQ", 0, 3, 0, 0, 64 + len(symbols), len(names), 0, 0, 1, 0)
        return header + symbols + names + sections

    @staticmethod
    def bitcode(source: str) -> bytes:
        """An object of link-time optimization, whose table of symbols names the source by its place in the block of the texts."""
        texts = f"x86_64-unknown-linux-gnu{source}".encode()
        table = bytes(52) + struct.pack("<II", 24, len(source)) + bytes(8)
        return b"BC\xc0\xde" + CompilerCacheTest.block(25, table) + CompilerCacheTest.block(23, texts)

    @staticmethod
    def block(number: int, blob: bytes) -> bytes:
        """A block with the definition of a record that holds one blob, and that record."""
        bits = [(2, 3), (2, 5), (1, 1), (1, 8), (0, 1), (5, 3), (4, 3)]
        size = len(blob)
        while size > 31:
            bits.append((size & 31 | 32, 6))
            size >>= 5
        bits.append((size, 6))
        value = width = 0
        for part, length in bits:
            value |= part << width
            width += length
        body = value.to_bytes((width + 31) // 32 * 4, "little") + blob + bytes(-len(blob) % 4) + bytes(4)
        return struct.pack("<II", 1 | number << 2 | 3 << 10, len(body) // 4) + body

    def compare(self, tmp_path: Path, monkeypatch, objects: dict[str, bytes]) -> None:
        folder = tmp_path / "build" / "engine" / "CMakeFiles" / "haylen-engine.dir" / "src"
        folder.mkdir(parents=True)
        for name, data in objects.items():
            (folder / name).write_bytes(data)
        spec = importlib.util.spec_from_file_location("compiler_cache_objects", CompilerCacheTest.SCRIPT)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        monkeypatch.setattr(sys, "argv", ["objects.py", str(tmp_path / "build")])
        module.ObjectSources.main()

    def test_objects_of_their_own_sources_pass(self, tmp_path, monkeypatch, capsys):
        objects = {
            "ReleaseBuilder.cpp.o": self.elf("ReleaseBuilder.cpp"),
            "ShardWriter.cpp.o": self.bitcode("engine/src/content/ShardWriter.cpp"),
            "CMakeCXXCompilerId.o": self.elf("CMakeCXXCompilerId.cpp"),
            "unix64.S.o": self.elf(""),
            "Page.cpp.o": b"\0asm\1\0\0\0",
        }
        self.compare(tmp_path, monkeypatch, objects)
        assert "3 objects name the source that they were compiled from, and 2 name none." in capsys.readouterr().out

    @pytest.mark.parametrize("form", ["elf", "bitcode"])
    def test_the_object_of_another_source_fails_the_job(self, tmp_path, monkeypatch, capsys, form):
        with pytest.raises(SystemExit) as ended:
            self.compare(tmp_path, monkeypatch, {"ReleaseBuilder.cpp.o": getattr(self, form)("ShardWriter.cpp")})
        assert ended.value.code == 1
        assert "ReleaseBuilder.cpp.o` was compiled from `ShardWriter.cpp`" in capsys.readouterr().out
