from pathlib import Path

import pytest

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.engine_tree import EngineTree
from haylen.cmake.toolchain_identity import ToolchainIdentity
from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.toolchains.linux_toolchain import LinuxToolchain
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands


class EngineTreeTest:
    """A build tree of the engine configures again when the shader compiler of another pin configured it, or when its configure failed, so its shaders and tests never use an old tool."""

    @staticmethod
    def tree(tmp_path: Path, monkeypatch: pytest.MonkeyPatch, compiler: Path) -> tuple[EngineTree, RecordedCommands]:
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "engine")
        monkeypatch.setattr(ShaderCompiler, "found", {"compiler": compiler})
        recorded = RecordedCommands(tmp_path)
        return EngineTree(recorded.context, "macos-debug"), recorded

    @staticmethod
    def cache(tree: EngineTree, text: str) -> None:
        tree.folder.mkdir(parents=True, exist_ok=True)
        (tree.folder / CMakeTree.CONFIGURED).write_text("", encoding="utf-8")
        (tree.folder / "CMakeCache.txt").write_text(text, encoding="utf-8")
        ToolchainIdentity({}).save(tree.folder / CMakeTree.TOOLCHAIN)

    def test_another_shader_compiler_configures_the_tree_again(self, tmp_path, monkeypatch):
        compiler = tmp_path / "haylen-shaderc-new" / "haylen-shaderc"
        tree, recorded = EngineTreeTest.tree(tmp_path, monkeypatch, compiler)
        cases = {
            f"HAYLEN_SHADERC:FILEPATH={tmp_path / 'haylen-shaderc-old' / 'haylen-shaderc'}\n": 1,
            f"HAYLEN_SHADERC:FILEPATH={compiler}\n": 0,
            "CMAKE_BUILD_TYPE:STRING=Debug\n": 1,
        }
        for cache, configures in cases.items():
            EngineTreeTest.cache(tree, cache)
            recorded.commands.clear()
            tree.ensure(["cmake", "-B", tree.folder])
            assert len(recorded.commands) == configures, cache

    @staticmethod
    def fail(command: list, **_: object) -> None:
        raise BuildError("The configure failed.")

    def test_a_tree_whose_configure_failed_configures_again(self, tmp_path, monkeypatch):
        compiler = tmp_path / "haylen-shaderc"
        tree, recorded = EngineTreeTest.tree(tmp_path, monkeypatch, compiler)
        EngineTreeTest.cache(tree, f"HAYLEN_SHADERC:FILEPATH={compiler}\n")
        assert tree.is_current()

        # A configure that fails leaves the cache of CMake without the record of a configured tree, so the next command configures again instead of building.
        monkeypatch.setattr(recorded.context.process, "run", EngineTreeTest.fail)
        with pytest.raises(BuildError):
            tree.configure(["cmake", "-B", tree.folder])
        assert not tree.is_current()

    def test_each_sanitizer_and_generator_has_a_tree_of_its_own(self):
        names = {
            EngineTree.host_name("Debug"),
            EngineTree.host_name("Debug", "address"),
            EngineTree.host_name("Debug", "thread"),
            EngineTree.host_name("Debug", suffix="xcode"),
            EngineTree.host_name("Release"),
        }
        assert len(names) == 5

    def test_the_tree_hands_the_engine_the_shader_compiler(self, tmp_path, monkeypatch):
        compiler = tmp_path / "haylen-shaderc"
        tree, _ = EngineTreeTest.tree(tmp_path, monkeypatch, compiler)
        command = [str(part) for part in tree.command("Debug", "-DHAYLEN_BUILD_TESTS=ON")]
        assert command[:5] == ["cmake", "-S", str(Repository.ROOT), "-B", str(tree.folder)]
        assert f"-DHAYLEN_SHADERC={compiler.as_posix()}" in command
        assert command[-1] == "-DHAYLEN_BUILD_TESTS=ON"

    def test_a_tree_of_other_compilers_starts_again_from_nothing(self, tmp_path, monkeypatch):
        compiler = tmp_path / "haylen-shaderc"
        tree, recorded = EngineTreeTest.tree(tmp_path, monkeypatch, compiler)
        clang = ["cmake", "-B", tree.folder, "-DCMAKE_C_COMPILER=/usr/bin/clang", "-DCMAKE_CXX_COMPILER=/usr/bin/clang++"]
        current = f"HAYLEN_SHADERC:FILEPATH={compiler}\n"

        EngineTreeTest.cache(tree, f"{current}CMAKE_C_COMPILER:FILEPATH=/usr/bin/clang\nCMAKE_CXX_COMPILER:FILEPATH=/usr/bin/clang++\n")
        (tree.folder / "object.o").write_bytes(b"")
        tree.ensure(clang)
        assert recorded.commands == [] and (tree.folder / "object.o").is_file(), "A tree of the same compilers keeps what it built."

        EngineTreeTest.cache(tree, f"{current}CMAKE_C_COMPILER:FILEPATH=/usr/bin/gcc\nCMAKE_CXX_COMPILER:FILEPATH=/usr/bin/g++\n")
        tree.ensure(clang)
        assert len(recorded.commands) == 1 and not (tree.folder / "object.o").exists(), "A tree that GCC configured configures again from nothing with Clang."

    def test_a_linux_tree_compiles_with_the_compilers_it_is_given_or_with_clang(self, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        monkeypatch.setattr(LinuxToolchain, "compilers", staticmethod(lambda: (Path("/usr/bin/clang"), Path("/usr/bin/clang++"))))
        assert EngineTree.compilers_of(EngineTree.host_options()) == (Path("/usr/bin/clang"), Path("/usr/bin/clang++"))
        assert EngineTree.compilers_of(EngineTree.host_options(compilers=(Path("/usr/bin/gcc"), Path("/usr/bin/g++")))) == (Path("/usr/bin/gcc"), Path("/usr/bin/g++"))
