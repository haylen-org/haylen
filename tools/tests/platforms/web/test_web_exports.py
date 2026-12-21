from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.platforms.web.web_exports import WebExports


class WebExportsTest:
    """The dynamic runtime of the web SDK exports to side modules what the libraries of its tree take from the C and C++ libraries, and the packaging of a plugin refuses a side module that imports anything else."""

    def test_lists_what_the_libraries_need_and_no_library_defines(self):
        output = "libhaylen.a[engine.o]:\nmalloc U\nhaylen_web_frame T 0 4\nzstd_compress U\nlibhaylen-runtime.a[zstd.o]:\nzstd_compress T 0 8\nmemcpy U\n"

        names = WebExports.of(EnginePartSymbols.parse(output))

        assert names == ("malloc", "memcpy")

    def test_writes_one_name_in_each_line_and_reads_them_back(self, tmp_path: Path):
        path = tmp_path / WebExports.FILE

        WebExports.write(path, ("malloc", "memcpy"))

        assert path.read_text(encoding="utf-8") == "malloc\nmemcpy\n"
        assert WebExports.read(path) == frozenset({"malloc", "memcpy"})

    def test_asks_to_build_the_sdk_again_without_the_list(self, tmp_path: Path):
        with pytest.raises(BuildError, match="haylen sdk build --target web --dynamic-runtime"):
            WebExports.read(tmp_path / WebExports.FILE)

    def test_takes_the_imports_that_the_runtime_exports_or_the_dynamic_linker_gives(self, tmp_path: Path):
        WebExports.check("side module", tmp_path / "libhaylen-plugin-maps.so", ["malloc", "memory", "__stack_pointer"], frozenset({"malloc"}))

    def test_names_every_import_that_the_runtime_does_not_export(self, tmp_path: Path):
        with pytest.raises(BuildError) as raised:
            WebExports.check("side module", tmp_path / "libhaylen-plugin-maps.so", ["malloc", "zstd_compress", "png_read"], frozenset({"malloc"}))

        assert '"zstd_compress"' in str(raised.value)
        assert '"png_read"' in str(raised.value)
        assert '"malloc"' not in str(raised.value)
