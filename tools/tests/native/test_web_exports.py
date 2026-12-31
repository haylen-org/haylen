from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.web_exports import WebExports


class WebExportsTest:
    """The dynamic runtime of the web SDK exports to side modules what the libraries of its tree take from the C and C++ libraries, and the packaging of a plugin refuses a side module that imports anything else."""

    def test_lists_what_the_libraries_need_and_no_library_defines(self):
        output = "libhaylen.a[engine.o]:\nstat U\nhaylen_web_frame T 0 4\nzstd_compress U\nlibhaylen-runtime.a[zstd.o]:\nzstd_compress T 0 8\nmemcpy U\n"

        names = WebExports.of(EnginePartSymbols.parse(output), ("_Znwm",))

        assert set(names) - WebExports.C_LIBRARY == {"__c_longjmp", "__cpp_exception", "stat", "_Znwm"}
        assert list(names) == sorted(names)

    def test_offers_the_mathematics_and_the_strings_that_no_library_of_the_engine_calls(self):
        assert {"atan2f", "fmod", "strstr", "qsort"} <= set(WebExports.of([], ()))

    def test_writes_an_option_of_the_linker_for_each_name_and_reads_the_names_back(self, tmp_path: Path):
        path = tmp_path / WebExports.FILE

        WebExports.write(path, ("malloc", "memcpy"))

        assert path.read_text(encoding="utf-8") == "-Wl,--export-if-defined=malloc\n-Wl,--export-if-defined=memcpy\n"
        assert WebExports.read(path) == frozenset({"malloc", "memcpy"})

    def test_asks_to_build_the_sdk_again_without_the_list(self, tmp_path: Path):
        with pytest.raises(BuildError, match="haylen sdk build --target web --dynamic-runtime"):
            WebExports.read(tmp_path / WebExports.FILE)

    def test_names_every_import_that_neither_the_runtime_nor_the_dynamic_linker_gives(self, tmp_path: Path):
        WebExports.check("side module", tmp_path / "libhaylen-plugin-maps.so", ["malloc", "memory", "__stack_pointer"], frozenset({"malloc"}))
        with pytest.raises(BuildError) as raised:
            WebExports.check("side module", tmp_path / "libhaylen-plugin-maps.so", ["malloc", "zstd_compress", "png_read"], frozenset({"malloc"}))

        assert '"zstd_compress"' in str(raised.value)
        assert '"png_read"' in str(raised.value)
        assert '"malloc"' not in str(raised.value)
