import shutil
from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.toolchains.host_toolchain import HostToolchain
from haylen.toolchains.windows_toolchain import WindowsToolchain


class WindowsToolchainTest:
    """Windows builds compile with the MSVC of the developer environment of Visual Studio and link with the tools of its Windows SDK, which the trees name by their paths, so a GCC that comes first on the path, such as the one of Strawberry Perl, never compiles them and CMake never searches the path for them."""

    @staticmethod
    def developer_environment(tmp_path: Path, monkeypatch: pytest.MonkeyPatch, target: str = "x64") -> Path:
        """Makes this machine an x64 Windows machine whose path names the GCC of Strawberry Perl and neither MSVC nor the Windows SDK, and returns the `cl.exe` of its developer environment."""
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "windows"))
        monkeypatch.setattr(Host, "architecture", staticmethod(lambda: "x86_64"))
        tools = tmp_path / "MSVC" / "14.44.35207"
        compiler = tools / "bin" / "Hostx64" / target / "cl.exe"
        compiler.parent.mkdir(parents=True)
        compiler.write_bytes(b"")
        strawberry = tmp_path / "Strawberry" / "c" / "bin"
        strawberry.mkdir(parents=True)
        for name in ("gcc.exe", "g++.exe", "cc.exe", "c++.exe"):
            (strawberry / name).write_bytes(b"")
        sdk = tmp_path / "Windows Kits" / "10" / "bin" / "10.0.26100.0"
        (sdk / "x64").mkdir(parents=True)
        for name in ("rc.exe", "mt.exe"):
            (sdk / "x64" / name).write_bytes(b"")
        monkeypatch.setenv("PATH", str(strawberry))
        monkeypatch.setattr(shutil, "which", lambda name: str(strawberry / f"{name}.exe") if (strawberry / f"{name}.exe").is_file() else None)
        monkeypatch.setenv(WindowsToolchain.TOOLS, f"{tools}\\")
        monkeypatch.setenv(WindowsToolchain.HOST_ARCHITECTURE, "x64")
        monkeypatch.setenv(WindowsToolchain.TARGET_ARCHITECTURE, target)
        monkeypatch.setenv(WindowsToolchain.SDK_TOOLS, f"{sdk}\\")
        return compiler

    def test_a_windows_tree_compiles_with_the_msvc_of_the_developer_environment_whatever_the_path_names_first(self, tmp_path, monkeypatch):
        compiler = WindowsToolchainTest.developer_environment(tmp_path, monkeypatch)
        assert HostToolchain.compilers() == (compiler, compiler)

        options = EngineTree.host_options()
        assert options[:2] == ["-G", "Ninja"]
        assert f"-DCMAKE_C_COMPILER={compiler.as_posix()}" in options
        assert f"-DCMAKE_CXX_COMPILER={compiler.as_posix()}" in options
        sdk = tmp_path / "Windows Kits" / "10" / "bin" / "10.0.26100.0" / "x64"
        assert f"-DCMAKE_RC_COMPILER={(sdk / 'rc.exe').as_posix()}" in options
        assert f"-DCMAKE_MT={(sdk / 'mt.exe').as_posix()}" in options
        assert WindowsToolchain.status().version == "MSVC 14.44.35207"

    def test_a_developer_environment_without_the_windows_sdk_stops_before_cmake_runs(self, tmp_path, monkeypatch):
        WindowsToolchainTest.developer_environment(tmp_path, monkeypatch)
        monkeypatch.delenv(WindowsToolchain.SDK_TOOLS)
        with pytest.raises(MissingToolchainError) as raised:
            EngineTree.host_options()
        assert raised.value.message.startswith("Windows builds link with the Windows SDK, and this shell has no Windows SDK in its developer environment of Visual Studio.")
        assert WindowsToolchain.status().problem == raised.value.message

    def test_a_shell_without_the_developer_environment_stops_with_the_prompt_that_sets_it_up(self, tmp_path, monkeypatch):
        WindowsToolchainTest.developer_environment(tmp_path, monkeypatch)
        monkeypatch.delenv(WindowsToolchain.TOOLS)
        with pytest.raises(MissingToolchainError) as raised:
            HostToolchain.compilers()
        assert raised.value.message == f"Windows builds compile with MSVC, and this shell has no developer environment of Visual Studio. {WindowsToolchain.PROMPT}"
        assert WindowsToolchain.status().problem == raised.value.message

    def test_a_developer_environment_for_another_processor_stops_with_the_prompt_of_this_one(self, tmp_path, monkeypatch):
        WindowsToolchainTest.developer_environment(tmp_path, monkeypatch, target="x86")
        with pytest.raises(MissingToolchainError) as raised:
            HostToolchain.compilers()
        assert (
            raised.value.message
            == 'The developer environment of Visual Studio compiles for "x86", and the builds of this machine are for "x64". Open the developer prompt for "x64", such as with "-arch=x64".'
        )

    def test_other_systems_take_no_compiler_of_visual_studio(self, monkeypatch):
        for system in ("macos", "linux"):
            monkeypatch.setattr(Host, "system", staticmethod(lambda system=system: system))
            assert WindowsToolchain.compilers() is None
