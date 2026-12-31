from collections.abc import Sequence
from pathlib import Path

from haylen.native.wasm_module import WasmModule
from haylen.native.wasm_reader import WasmReader


class WasmModules:
    """Writes small WebAssembly modules that only name their imports, each with its kind, and their exports."""

    # What an import of each kind says about itself: the type of a function, a table and a memory without a maximum, a mutable number and a tag.
    TYPES = (b"\0", b"\x70\0\1", b"\0\1", b"\x7f\1", b"\0\0")

    @staticmethod
    def write(path: Path, imports: Sequence[tuple[str, int]], exports: Sequence[str]) -> Path:
        imported = b"".join(WasmModules.name("env") + WasmModules.name(name) + bytes([kind]) + WasmModules.TYPES[kind] for name, kind in imports)
        exported = b"".join(WasmModules.name(name) + b"\0\0" for name in exports)
        path.write_bytes(WasmReader.MAGIC + WasmModules.section(WasmModule.IMPORTS, len(imports), imported) + WasmModules.section(WasmModule.EXPORTS, len(exports), exported))
        return path

    @staticmethod
    def section(identifier: int, count: int, items: bytes) -> bytes:
        body = bytes([count]) + items
        # A size below 16384 takes two bytes of seven bits each.
        return bytes([identifier, len(body) & 0x7F | 0x80, len(body) >> 7]) + body

    @staticmethod
    def name(text: str) -> bytes:
        return bytes([len(text)]) + text.encode("utf-8")
