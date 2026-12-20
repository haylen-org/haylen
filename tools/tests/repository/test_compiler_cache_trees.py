import json
import os
import shutil
import socket
import subprocess
from pathlib import Path

import pytest


@pytest.mark.compiler_cache
class CompilerCacheTreesTest:
    """Two build trees share the objects of sccache through `SCCACHE_BASEDIRS`, as the worktrees of the lines and the jobs of CI do, and an object that the second tree takes from the cache still follows the headers of that tree, so an edit of a header of the second tree compiles the object again with it. It runs the sccache of the build, which `SCCACHE_PATH` names in CI or the path holds, with a cache of its own on disk, so it runs only when asked for with `-m compiler_cache`, as the job `tests` of CI does on Linux and macOS."""

    TIMEOUT = 300
    OBJECT = Path("CMakeFiles") / "proof.dir" / "proof.cpp.o"

    @staticmethod
    def program(name: str) -> str:
        path = shutil.which(name)
        if path is None:
            pytest.fail(f"The test of the compiler cache needs {name} on the path. Run it where the build compiles through sccache.")
        return path

    @staticmethod
    def sccache() -> str:
        return os.environ.get("SCCACHE_PATH") or CompilerCacheTreesTest.program("sccache")

    @staticmethod
    def write_tree(folder: Path, name: str) -> None:
        folder.mkdir(parents=True)
        (folder / "CMakeLists.txt").write_text("cmake_minimum_required(VERSION 3.28)\nproject(proof CXX)\nadd_library(proof STATIC proof.cpp)\n", encoding="utf-8")
        (folder / "proof.hpp").write_text(f"#pragma once\n#define PROOF_NAME {name}\n", encoding="utf-8")
        (folder / "proof.cpp").write_text('#include "proof.hpp"\nint PROOF_NAME() { return 0; }\n', encoding="utf-8")

    @staticmethod
    def free_port() -> int:
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            return probe.getsockname()[1]

    @staticmethod
    def environment(cache: Path, trees: tuple[Path, ...], direct: bool) -> dict[str, str]:
        """The environment of a server of sccache with a cache of its own on disk, without the remote cache of the job."""
        kept = {key: value for key, value in os.environ.items() if not key.startswith(("SCCACHE_", "AWS_", "CMAKE_"))}
        kept["SCCACHE_DIR"] = str(cache)
        kept["SCCACHE_BASEDIRS"] = os.pathsep.join(str(tree) for tree in trees)
        kept["SCCACHE_SERVER_PORT"] = str(CompilerCacheTreesTest.free_port())
        kept["SCCACHE_IDLE_TIMEOUT"] = "0"
        kept["SCCACHE_DIRECT"] = "true" if direct else "false"
        return kept

    @staticmethod
    def run(command: list[str], environment: dict[str, str]) -> str:
        completed = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=CompilerCacheTreesTest.TIMEOUT, check=False)
        assert completed.returncode == 0, f"{' '.join(command)} failed:\n{completed.stdout}\n{completed.stderr}"
        return completed.stdout

    @staticmethod
    def build(source: Path, sccache: str, environment: dict[str, str]) -> Path:
        build = source.parent / "build"
        cmake = CompilerCacheTreesTest.program("cmake")
        CompilerCacheTreesTest.run([cmake, "-S", str(source), "-B", str(build), "-G", "Ninja", f"-DCMAKE_CXX_COMPILER_LAUNCHER={sccache}"], environment)
        CompilerCacheTreesTest.run([CompilerCacheTreesTest.program("ninja"), "-C", str(build)], environment)
        return build

    @staticmethod
    def hits(sccache: str, environment: dict[str, str]) -> int:
        stats = json.loads(CompilerCacheTreesTest.run([sccache, "--show-stats", "--stats-format", "json"], environment))
        return sum(stats["stats"]["cache_hits"]["counts"].values())

    @pytest.mark.parametrize("direct", [False, True], ids=["preprocessor", "direct"])
    def test_a_header_edit_compiles_again_an_object_that_another_tree_cached(self, tmp_path: Path, direct: bool):
        # The real path of the folder, since CMake and the compiler name the files by it.
        root = tmp_path.resolve()
        first = root / "first"
        second = root / "second"
        CompilerCacheTreesTest.write_tree(first / "source", "proof_one")
        CompilerCacheTreesTest.write_tree(second / "source", "proof_one")
        sccache = CompilerCacheTreesTest.sccache()
        environment = CompilerCacheTreesTest.environment(root / "cache", (first, second), direct)

        CompilerCacheTreesTest.run([sccache, "--start-server"], environment)
        try:
            CompilerCacheTreesTest.build(first / "source", sccache, environment)
            build = CompilerCacheTreesTest.build(second / "source", sccache, environment)
            assert CompilerCacheTreesTest.hits(sccache, environment) >= 1

            deps = CompilerCacheTreesTest.run([CompilerCacheTreesTest.program("ninja"), "-C", str(build), "-t", "deps"], environment)
            assert str(second / "source" / "proof.hpp") in deps
            assert str(first) not in deps

            (second / "source" / "proof.hpp").write_text("#pragma once\n#define PROOF_NAME proof_two\n", encoding="utf-8")
            CompilerCacheTreesTest.run([CompilerCacheTreesTest.program("ninja"), "-C", str(build)], environment)
            assert b"proof_two" in (build / CompilerCacheTreesTest.OBJECT).read_bytes()
        finally:
            CompilerCacheTreesTest.run([sccache, "--stop-server"], environment)
