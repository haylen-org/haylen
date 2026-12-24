import os
import subprocess
from pathlib import Path

from haylen.core.repository import Repository


class SdkContractTest:
    """The headers of an SDK keep the times of the sources that they come from, so one that changed before a plugin was built looks older than the objects of the plugin once a later SDK brings it. The CMake package of the SDK compiles every source again for a new version of the contract, so no object of an earlier contract stays beside a definition with the new number."""

    TIMEOUT = 120
    PROJECT = """cmake_minimum_required(VERSION 3.25)
project(part C)
include("{module}")
add_library(sdk INTERFACE IMPORTED)
set_target_properties(sdk PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "{include}")
haylen_follow_contract("{include}" sdk)
add_library(part STATIC uses.c defines.c)
target_link_libraries(part PRIVATE sdk)
"""

    @staticmethod
    def run(*command: object) -> str:
        completed = subprocess.run([str(part) for part in command], capture_output=True, text=True, timeout=SdkContractTest.TIMEOUT, check=False)
        assert completed.returncode == 0, f"{completed.stdout}\n{completed.stderr}"
        return completed.stdout

    @staticmethod
    def bring(include: Path, size: int, version: int, seconds_ago: int) -> None:
        """Writes the headers of an SDK, whose header of a context carries a time of the past."""
        context = include / "context.h"
        context.write_text(f"enum {{ CONTEXT_SIZE = {size} }};\n", encoding="utf-8")
        past = context.stat().st_mtime - seconds_ago
        os.utime(context, (past, past))
        header = include / "haylen" / "contract" / "c" / "HaylenContractVersion.h"
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(f"enum {{ HAYLEN_CONTRACT_VERSION = {version} }};\n", encoding="utf-8")

    def test_a_new_contract_compiles_the_sources_whose_headers_look_old(self, tmp_path):
        include = tmp_path / "include"
        include.mkdir()
        SdkContractTest.bring(include, size=1, version=7, seconds_ago=7200)
        module = Repository.ENGINE / "cmake" / "haylen-sdk-contract.cmake"
        (tmp_path / "CMakeLists.txt").write_text(SdkContractTest.PROJECT.format(module=module.as_posix(), include=include.as_posix()), encoding="utf-8")
        (tmp_path / "uses.c").write_text('#include "context.h"\nint used(void) {\n    return CONTEXT_SIZE;\n}\n', encoding="utf-8")
        (tmp_path / "defines.c").write_text('#include "haylen/contract/c/HaylenContractVersion.h"\nint defined(void) {\n    return HAYLEN_CONTRACT_VERSION;\n}\n', encoding="utf-8")
        tree = tmp_path / "tree"
        SdkContractTest.run("cmake", "-S", tmp_path, "-B", tree, "-G", "Ninja")
        SdkContractTest.run("cmake", "--build", tree)

        SdkContractTest.bring(include, size=2, version=8, seconds_ago=3600)
        SdkContractTest.run("cmake", "-S", tmp_path, "-B", tree)
        built = SdkContractTest.run("cmake", "--build", tree)
        assert "uses.c" in built and "defines.c" in built
