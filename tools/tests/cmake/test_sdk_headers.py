import os
import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.core.repository import Repository


class SdkHeadersTest:
    """The headers of an SDK keep the times of the sources that they come from, so one that changed before a project was built looks older than the objects of the project once a later SDK brings it. The CMake package of the SDK compiles every source again for an SDK with other headers, so no object that holds the earlier form of a class or of a table of the contract stays."""

    TIMEOUT = 120
    PROJECT = """cmake_minimum_required(VERSION 3.25)
project(part CXX)
find_package(haylen CONFIG REQUIRED)
add_library(part STATIC first.cpp second.cpp)
target_link_libraries(part PRIVATE haylen::native)
"""
    TABLE = "haylen/contract/c/HaylenTest.h"
    CLASS = "haylen/ui/Panel.hpp"

    @staticmethod
    def run(*command: object) -> str:
        completed = subprocess.run([str(part) for part in command], capture_output=True, text=True, timeout=SdkHeadersTest.TIMEOUT, check=False)
        assert completed.returncode == 0, f"{completed.stdout}\n{completed.stderr}"
        return completed.stdout

    @staticmethod
    def install(sdk: Path, sizes: dict[str, int], hours_ago: int) -> None:
        """Installs an SDK of native libraries with headers whose time lies in the past, as the install of the engine does."""
        package = sdk / "lib" / "cmake" / "haylen"
        package.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(Repository.ENGINE / "cmake" / "haylen-apple-config.cmake", package / "haylen-config.cmake")
        for name, size in sizes.items():
            header = sdk / "include" / name
            header.parent.mkdir(parents=True, exist_ok=True)
            header.write_text(f"struct {header.stem} {{\n    int fields[{size}];\n}};\n", encoding="utf-8")
            past = header.stat().st_mtime - hours_ago * 3600
            os.utime(header, (past, past))
        script = Repository.ENGINE / "cmake" / "haylen-hash-headers.cmake"
        SdkHeadersTest.run("cmake", f"-DHAYLEN_SDK_INCLUDE={(sdk / 'include').as_posix()}", f"-DHAYLEN_SDK_HEADERS_FILE={(package / 'haylen-sdk-headers.cmake').as_posix()}", "-P", script)

    @pytest.mark.parametrize("changed", [TABLE, CLASS])
    def test_an_sdk_with_a_changed_header_that_looks_old_compiles_every_source_again(self, tmp_path, changed):
        sdk = tmp_path / "sdk"
        SdkHeadersTest.install(sdk, {SdkHeadersTest.TABLE: 1, SdkHeadersTest.CLASS: 1}, hours_ago=2)
        (tmp_path / "CMakeLists.txt").write_text(SdkHeadersTest.PROJECT, encoding="utf-8")
        for source in ("first.cpp", "second.cpp"):
            (tmp_path / source).write_text(f'#include "{changed}"\nint {Path(source).stem}() {{\n    return sizeof({Path(changed).stem});\n}}\n', encoding="utf-8")
        tree = tmp_path / "tree"
        SdkHeadersTest.run("cmake", "-S", tmp_path, "-B", tree, "-G", "Ninja", f"-DCMAKE_PREFIX_PATH={sdk.as_posix()}")
        SdkHeadersTest.run("cmake", "--build", tree)

        SdkHeadersTest.install(sdk, {SdkHeadersTest.TABLE: 1, SdkHeadersTest.CLASS: 1}, hours_ago=1)
        assert ".cpp" not in SdkHeadersTest.run("cmake", "--build", tree)

        SdkHeadersTest.install(sdk, {SdkHeadersTest.TABLE: 1, SdkHeadersTest.CLASS: 1} | {changed: 2}, hours_ago=1)
        built = SdkHeadersTest.run("cmake", "--build", tree)
        assert "first.cpp" in built and "second.cpp" in built
