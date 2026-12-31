from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.native.side_module import SideModule
from haylen.native.wasm_module import WasmModule
from haylen.native.wasm_reader import WasmReader
from haylen.native.web_exports import WebExports
from tests.support.wasm_modules import WasmModules


class WasmModuleTest:
    """The names of a linked WebAssembly module, which tell what the engine part of a plugin needs from the dynamic runtime of the web and what that runtime offers."""

    def test_reads_the_imports_of_every_kind_and_the_exports(self, tmp_path: Path):
        path = WasmModules.write(tmp_path / "part.so", (("memory", 2), ("table", 1), ("__stack_pointer", 3), ("__cpp_exception", 4), ("malloc", 0)), ("entry", "helper"))
        module = WasmModule.load(path)

        assert module.imports == ("memory", "table", "__stack_pointer", "__cpp_exception", "malloc")
        assert module.exports == ("entry", "helper")

    def test_a_side_module_that_needs_a_function_that_the_runtime_lacks_is_refused(self, tmp_path: Path):
        module = WasmModules.write(tmp_path / "part.so", (("__stack_pointer", 3), ("malloc", 0), ("fopen", 0), ("helper", 0)), ("entry", "helper"))

        assert SideModule.needs(module) == ["__stack_pointer", "fopen", "malloc"]
        with pytest.raises(BuildError, match='It needs "fopen"'):
            WebExports.check("side module", module, SideModule.needs(module), frozenset({"malloc"}))

    def test_the_runtime_offers_what_it_exports_and_the_functions_of_its_script(self, tmp_path: Path):
        runtime = WasmModules.write(tmp_path / "haylen.wasm", (("emscripten_get_now", 0),), ("__stack_pointer", "malloc"))
        assert WebExports.offered(("emscripten_get_now", "malloc", "realloc"), runtime) == ("emscripten_get_now", "malloc")

    def test_a_runtime_without_its_stack_pointer_is_refused(self, tmp_path: Path):
        runtime = WasmModules.write(tmp_path / "haylen.wasm", (), ("malloc",))
        with pytest.raises(BuildError, match="does not export its stack pointer"):
            WebExports.offered(("malloc",), runtime)

    def test_a_damaged_module_is_refused(self, tmp_path: Path):
        path = tmp_path / "part.so"
        path.write_bytes(WasmReader.MAGIC + b"\2\x7f")
        with pytest.raises(BuildError, match="Build it again"):
            WasmModule.load(path)
