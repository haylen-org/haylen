from collections.abc import Sequence
from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.native.wasm_module import WasmModule
from haylen.toolchains.emscripten import Emscripten


class SideModule:
    """A side module of the dynamic linking of Emscripten, such as the engine part of a plugin that the dynamic runtime of the web SDK loads, which exports its entries alone and imports what the main module that loads it exports."""

    # The settings of its link, which match the exceptions, the `longjmp` and the optimization of the main module.
    OPTIONS = ("-sSIDE_MODULE=2", "-O2", "-fwasm-exceptions", "-sSUPPORT_LONGJMP=wasm")

    @staticmethod
    def link(context: ToolingContext, inputs: Sequence[object], entries: Sequence[str], module: Path) -> Path:
        """Links the inputs, position-independent objects and libraries with the options that belong to them, into the module."""
        context.process.run([Emscripten.emcc(), *SideModule.OPTIONS, "-sEXPORTED_FUNCTIONS=" + ",".join(f"_{entry}" for entry in entries), *inputs, "-o", module])
        return module

    @staticmethod
    def needs(module: Path) -> list[str]:
        """The names that the module takes from the main module, which are those that it imports and does not define itself, since it reaches its own functions through imports too where another module may define them."""
        names = WasmModule.load(module)
        return sorted(set(names.imports) - set(names.exports))
