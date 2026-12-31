from dataclasses import dataclass
from pathlib import Path

from haylen.native.wasm_reader import WasmReader


@dataclass(frozen=True)
class WasmModule:
    """The names that a linked WebAssembly module imports and exports, read from its own sections, since `llvm-nm` lists the imports of an object alone and none of a linked module."""

    imports: tuple[str, ...]
    exports: tuple[str, ...]

    IMPORTS = 2
    EXPORTS = 7

    @staticmethod
    def load(path: Path) -> WasmModule:
        module = WasmReader.open(path)
        imports: list[str] = []
        exports: list[str] = []
        while not module.ended:
            identifier, section = module.part()
            if identifier == WasmModule.IMPORTS:
                for _ in range(section.number()):
                    section.name()
                    imports.append(section.name())
                    section.skip_type()
            elif identifier == WasmModule.EXPORTS:
                for _ in range(section.number()):
                    exports.append(section.name())
                    section.take(1)
                    section.number()
        return WasmModule(tuple(imports), tuple(exports))
