from pathlib import Path

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.toolchain_identity import ToolchainIdentity
from tests.support.recorded_commands import RecordedCommands


class ToolchainIdentityTest:
    """A build tree records the toolchain that configured it, the versions of its compilers and, for the compilers of Apple, the Xcode with its developer folder, and starts again from nothing with a sentence that says why when that toolchain changed, since objects of two toolchains in one program can crash it."""

    XCODE = "/Applications/Xcode.app/Contents/Developer"
    APPLE_CLANG = "Apple clang version 21.0.0 (clang-2100.4.1.1)\nTarget: arm64-apple-darwin27.2.0\nThread model: posix\n"

    def setup_method(self) -> None:
        self.answers: dict[str, str] = {}

    def answer(self, command: list[str]) -> str:
        return self.answers.get(" ".join(Path(part).name if index == 0 else part for index, part in enumerate(command)), "")

    def configured_tree(self, tmp_path: Path) -> tuple[CMakeTree, RecordedCommands]:
        """A tree that CMake configured with the compilers `cc` and `c++` of the folder `bin`, which hold nothing, since the tree only asks them for their versions."""
        compilers = tmp_path / "bin"
        compilers.mkdir()
        for name in ("cc", "c++"):
            (compilers / name).write_bytes(b"")
        recorded = RecordedCommands(tmp_path, answer=self.answer)
        tree = CMakeTree(recorded.context, tmp_path / "build" / "engine" / "macos-debug")
        tree.folder.mkdir(parents=True)
        (tree.folder / "CMakeCache.txt").write_text(f"CMAKE_C_COMPILER:FILEPATH={compilers / 'cc'}\nCMAKE_CXX_COMPILER:FILEPATH={compilers / 'c++'}\n", encoding="utf-8")
        tree.configure(["cmake", "-B", tree.folder])
        (tree.folder / "object.o").write_bytes(b"object")
        return tree, recorded

    def xcode(self, version: str, build: str, developer: str) -> None:
        self.answers["cc --version"] = ToolchainIdentityTest.APPLE_CLANG
        self.answers["c++ --version"] = ToolchainIdentityTest.APPLE_CLANG
        self.answers["xcodebuild -version"] = f"Xcode {version}\nBuild version {build}\n"
        self.answers["xcode-select --print-path"] = f"{developer}\n"

    def test_a_tree_of_one_language_keeps_its_compiler_and_starts_again_for_another(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        tree = CMakeTree(recorded.context, tmp_path / "build")
        tree.folder.mkdir()
        clang, gcc = (Path("/usr/bin/clang"), Path("/usr/bin/clang++")), (Path("/usr/bin/gcc"), Path("/usr/bin/g++"))
        for cache in ("CMAKE_CXX_COMPILER:FILEPATH=/usr/bin/clang++\n", "CMAKE_C_COMPILER:FILEPATH=/usr/bin/clang\n"):
            (tree.folder / "CMakeCache.txt").write_text(cache, encoding="utf-8")
            assert tree.holds_compiler(clang) and not tree.holds_compiler(gcc), cache

    def test_another_xcode_behind_the_same_compilers_configures_the_tree_again_from_nothing(self, tmp_path):
        self.xcode("27.0", "27A5218g", ToolchainIdentityTest.XCODE)
        tree, recorded = self.configured_tree(tmp_path)
        recorded_identity = ToolchainIdentity.load(tree.folder / CMakeTree.TOOLCHAIN)
        assert recorded_identity is not None
        assert recorded_identity.xcode == "Xcode 27.0 (27A5218g)" and recorded_identity.developer == ToolchainIdentityTest.XCODE

        tree.clear_for(None)
        assert (tree.folder / "object.o").is_file(), "A tree of the same Xcode keeps what it built."

        self.xcode("27.2", "27B52", "/Applications/Xcode-27.2.app/Contents/Developer")
        tree.clear_for(None)
        assert not tree.folder.exists()
        said = " ".join(recorded.output.getvalue().split())
        assert "Xcode 27.0 (27A5218g) in /Applications/Xcode.app/Contents/Developer became Xcode 27.2 (27B52) in /Applications/Xcode-27.2.app/Contents/Developer" in said
        assert "so it configures again from nothing." in said

    def test_another_developer_folder_of_the_same_xcode_version_configures_the_tree_again(self, tmp_path):
        self.xcode("27.2", "27B52", ToolchainIdentityTest.XCODE)
        tree, _ = self.configured_tree(tmp_path)

        self.xcode("27.2", "27B52", "/Applications/Xcode-beta.app/Contents/Developer")
        tree.clear_for(None)
        assert not tree.folder.exists()

    def test_a_compiler_updated_in_place_configures_the_tree_again(self, tmp_path):
        self.answers = {"cc --version": "Ubuntu clang version 21.1.8 (1ubuntu1)\n", "c++ --version": "Ubuntu clang version 21.1.8 (1ubuntu1)\n"}
        tree, recorded = self.configured_tree(tmp_path)
        assert not any(command[0] == "xcodebuild" for command in recorded.commands), "Only the compilers of Apple come from an Xcode."

        tree.clear_for(None)
        assert tree.folder.is_dir()

        self.answers["c++ --version"] = "Ubuntu clang version 22.1.0 (1ubuntu1)\n"
        tree.clear_for(None)
        assert not tree.folder.exists()
        assert 'reported "Ubuntu clang version 21.1.8 (1ubuntu1)" and now reports "Ubuntu clang version 22.1.0 (1ubuntu1)"' in " ".join(recorded.output.getvalue().split())

    def test_a_compiler_that_is_gone_configures_the_tree_again(self, tmp_path):
        self.answers = {"cc --version": "clang version 21.1.8\n", "c++ --version": "clang version 21.1.8\n"}
        tree, _ = self.configured_tree(tmp_path)

        (tmp_path / "bin" / "c++").unlink()
        tree.clear_for(None)
        assert not tree.folder.exists()

    def test_a_tree_of_another_ndk_that_is_still_installed_configures_again(self, tmp_path):
        self.answers = {"cc --version": "clang version 21.1.8\n", "c++ --version": "clang version 21.1.8\n"}
        tree, _ = self.configured_tree(tmp_path)
        toolchain = tmp_path / "ndk" / "29" / "android.toolchain.cmake"
        with (tree.folder / "CMakeCache.txt").open("a", encoding="utf-8") as cache:
            cache.write(f"\nCMAKE_TOOLCHAIN_FILE:FILEPATH={toolchain.as_posix()}\n")

        tree.clear_for(None, toolchain)
        assert tree.folder.is_dir()

        tree.clear_for(None, tmp_path / "ndk" / "30" / "android.toolchain.cmake")
        assert not tree.folder.exists()

    def test_a_tree_without_a_record_of_its_toolchain_configures_again(self, tmp_path):
        self.answers = {"cc --version": "clang version 21.1.8\n", "c++ --version": "clang version 21.1.8\n"}
        tree, recorded = self.configured_tree(tmp_path)

        (tree.folder / CMakeTree.TOOLCHAIN).unlink()
        tree.clear_for(None)
        assert not tree.folder.exists()
        assert "keeps no record of the toolchain that configured it" in " ".join(recorded.output.getvalue().split())

    def test_msvc_is_known_by_the_version_of_its_tools(self, tmp_path):
        compiler = tmp_path / "VC" / "Tools" / "MSVC" / "14.44.35207" / "bin" / "Hostx64" / "x64" / "cl.exe"
        compiler.parent.mkdir(parents=True)
        compiler.write_bytes(b"")
        recorded = RecordedCommands(tmp_path)

        identity = ToolchainIdentity.of(recorded.context, [str(compiler)])
        assert identity.compilers == {str(compiler): "MSVC 14.44.35207 with its messages in English"}
        assert recorded.commands == [], "MSVC answers no version without compiling, so the tooling never runs it."
