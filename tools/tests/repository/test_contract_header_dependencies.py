import os
import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.repository import Repository


@pytest.mark.compiler_cache
class ContractHeaderDependenciesTest:
    """The C plugin of the engine tests follows the generated headers of the contract that it includes, so a change of the contract, such as a new version, compiles the plugin again instead of linking the plugin of the earlier contract into the tests. It reads the Debug tree of this machine that `haylen engine test` built, whose objects may come from the compiler cache, so it runs only when asked for with `-m compiler_cache` after that build, as the job `tests` of CI does on Linux and macOS."""

    TIMEOUT = 300
    TARGET = "haylen-test-c-plugin"
    SOURCE = "CounterPlugin.c"
    HEADER = Repository.ENGINE / "include" / "haylen" / "contract" / "c" / "HaylenContractVersion.h"

    @staticmethod
    def ninja(tree: Path, *arguments: str) -> str:
        ninja = shutil.which("ninja")
        assert ninja is not None, "The test of the contract headers needs ninja on the path."
        completed = subprocess.run([ninja, "-C", str(tree), *arguments], capture_output=True, text=True, timeout=ContractHeaderDependenciesTest.TIMEOUT, check=False)
        assert completed.returncode == 0, f"ninja {' '.join(arguments)} failed:\n{completed.stdout}\n{completed.stderr}"
        return completed.stdout

    @staticmethod
    def tree() -> Path:
        tree = Repository.ENGINE_BUILDS / EngineTree.host_name("Debug")
        if not (tree / "build.ninja").is_file():
            pytest.fail(f'The test of the contract headers reads the tree `{tree}`, which holds no build. Build it with "haylen engine test" first.')
        return tree

    @staticmethod
    def object(tree: Path) -> str:
        targets = ContractHeaderDependenciesTest.ninja(tree, "-t", "targets", "all").splitlines()
        objects = [line.split(":")[0] for line in targets if f"{ContractHeaderDependenciesTest.TARGET}.dir" in line and line.split(":")[0].endswith(f"{ContractHeaderDependenciesTest.SOURCE}.o")]
        assert len(objects) == 1, f"The tree `{tree}` holds no single object of {ContractHeaderDependenciesTest.SOURCE}: {objects}."
        return objects[0]

    def test_a_change_of_the_contract_headers_compiles_the_c_plugin_again(self):
        tree = ContractHeaderDependenciesTest.tree()
        target = ContractHeaderDependenciesTest.object(tree)
        header = ContractHeaderDependenciesTest.HEADER

        deps = ContractHeaderDependenciesTest.ninja(tree, "-t", "deps", target)
        assert str(header) in deps or str(header.resolve()) in deps

        # A later time of the header is a change for ninja, and the time it had keeps the tree as it was built.
        times = header.stat()
        os.utime(header, ns=(times.st_atime_ns, times.st_mtime_ns + 60 * 10**9))
        try:
            planned = ContractHeaderDependenciesTest.ninja(tree, "-n", ContractHeaderDependenciesTest.TARGET)
        finally:
            os.utime(header, ns=(times.st_atime_ns, times.st_mtime_ns))
        assert ContractHeaderDependenciesTest.SOURCE in planned
