import json
import subprocess
from pathlib import Path

from haylen.core.repository import Repository


class ObjectPathsCheckTest:
    """The check of the objects of a build tree reads the objects that the compile commands of the tree make, so the objects of an earlier source folder of a dependency, which stay in the tree once a new version or patch of the dependency moves its sources, never fail it, while an object of the build that names a folder of the machine does."""

    SCRIPT = Repository.ENGINE / "tests" / "cmake" / "object-paths-check.cmake"

    @staticmethod
    def tree(tmp_path: Path, current: bytes) -> tuple[Path, Path]:
        """A tree whose one compile command makes an object of the current source folder of a dependency, next to the object of its earlier folder, which names the cache of the dependencies."""
        cache = tmp_path / "cpm"
        tree = tmp_path / "build"
        objects = tree / "_deps" / "jolt-build" / "CMakeFiles" / "Jolt.dir"
        old = objects / cache.relative_to("/") / "jolt" / "7aa7e4c0" / "Body.cpp.o"
        new = objects / cache.relative_to("/") / "jolt" / "ceba78e2" / "Body.cpp.o"
        old.parent.mkdir(parents=True)
        new.parent.mkdir(parents=True)
        old.write_bytes(b"\x00" + str(cache / "jolt" / "7aa7e4c0" / "Body.cpp").encode() + b"\x00")
        new.write_bytes(current)
        commands = [{"directory": str(tree), "command": "c++ -c Body.cpp", "file": str(cache / "jolt" / "ceba78e2" / "Body.cpp"), "output": str(new)}]
        (tree / "compile_commands.json").write_text(json.dumps(commands, indent=2), encoding="utf-8")
        return tree, cache

    @staticmethod
    def check(tree: Path, cache: Path) -> subprocess.CompletedProcess:
        return subprocess.run(["cmake", f"-DTREE={tree}", f"-DFOLDERS={tree},{cache}", "-P", ObjectPathsCheckTest.SCRIPT], capture_output=True, text=True, check=False)

    def test_the_objects_of_an_earlier_source_folder_of_a_dependency_stay_out(self, tmp_path):
        tree, cache = ObjectPathsCheckTest.tree(tmp_path, b"\x00deps/jolt/ceba78e2/Body.cpp\x00")
        result = ObjectPathsCheckTest.check(tree, cache)
        assert result.returncode == 0, result.stderr
        assert "None of the 1 objects" in result.stdout

    def test_an_object_of_the_build_that_names_a_folder_of_the_machine_fails(self, tmp_path):
        tree, cache = ObjectPathsCheckTest.tree(tmp_path, b"\x00" + str(tmp_path / "cpm" / "jolt" / "ceba78e2" / "Body.cpp").encode() + b"\x00")
        result = ObjectPathsCheckTest.check(tree, cache)
        assert result.returncode != 0
        assert "ceba78e2/Body.cpp.o" in result.stderr and "7aa7e4c0" not in result.stderr
