import subprocess
from pathlib import Path

import pytest

from haylen.core.host import Host
from haylen.core.repository import Repository


class EnginePartExportsTest:
    """The engine part of a plugin holds libraries whose symbols are visible, such as the C++ library of the sysroot of Linux, and the parts of one app must never share them, since each one may come from another compiler."""

    TIMEOUT = 120
    PROJECT = """cmake_minimum_required(VERSION 3.28)
project(parts C)
include("{module}")
add_library(headers INTERFACE)
haylen_export_entries_alone(headers)
add_library(bundled STATIC bundled.c)
set_target_properties(bundled PROPERTIES POSITION_INDEPENDENT_CODE ON)
foreach(name haylen-plugin-wind wind)
  add_library(${{name}} SHARED part.c)
  target_link_libraries(${{name}} PRIVATE headers bundled)
endforeach()
"""

    @staticmethod
    def run(*command: object) -> str:
        completed = subprocess.run([str(part) for part in command], capture_output=True, text=True, timeout=EnginePartExportsTest.TIMEOUT, check=False)
        assert completed.returncode == 0, f"{completed.stdout}\n{completed.stderr}"
        return completed.stdout

    @staticmethod
    def exports(library: Path) -> set[str]:
        """The functions that a shared library lets others see."""
        lines = EnginePartExportsTest.run("nm", "-D", "--defined-only", library).splitlines()
        return {line.split()[-1] for line in lines if line.split()[-2] == "T"} - {"_init", "_fini"}

    @pytest.mark.skipif(Host.system() != "linux", reason="Only the linkers of Linux read the version script of an engine part.")
    def test_a_part_shows_its_entries_alone_and_a_native_library_every_function(self, tmp_path):
        module = Repository.ENGINE / "cmake" / "haylen-engine-part.cmake"
        (tmp_path / "CMakeLists.txt").write_text(EnginePartExportsTest.PROJECT.format(module=module.as_posix()), encoding="utf-8")
        (tmp_path / "bundled.c").write_text("int bundled(void) {\n    return 1;\n}\n", encoding="utf-8")
        entries = "".join(f"int {name}(void) {{\n    return bundled();\n}}\n" for name in ("haylen_plugin_wind", "haylen_plugin_wind_process", "wind_speed"))
        (tmp_path / "part.c").write_text(f"int bundled(void);\n{entries}", encoding="utf-8")
        EnginePartExportsTest.run("cmake", "-S", tmp_path, "-B", tmp_path / "tree", "-G", "Ninja")
        EnginePartExportsTest.run("cmake", "--build", tmp_path / "tree")

        assert EnginePartExportsTest.exports(tmp_path / "tree" / "libhaylen-plugin-wind.so") == {"haylen_plugin_wind", "haylen_plugin_wind_process"}
        assert EnginePartExportsTest.exports(tmp_path / "tree" / "libwind.so") == {"haylen_plugin_wind", "haylen_plugin_wind_process", "wind_speed", "bundled"}
