import shutil
from pathlib import Path

import pytest

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.toolchains.linux_toolchain import LinuxToolchain


class LinuxToolchainTest:
    """Linux builds compile with Clang and link with lld, whose tools the tooling finds on the path, and a missing tool names the command of the package manager of the distribution that installs them."""

    def test_names_the_install_command_of_the_family_of_the_distribution(self):
        releases = {
            'ID=ubuntu\nID_LIKE=debian\nVERSION_ID="24.04"\n': "sudo apt install clang lld llvm libclang-rt-dev make patch",
            "ID=linuxmint\nID_LIKE='ubuntu debian'\n": "sudo apt install clang lld llvm libclang-rt-dev make patch",
            'ID="fedora"\n': "sudo dnf install clang lld llvm compiler-rt make patch",
            'ID="rocky"\nID_LIKE="rhel centos fedora"\n': "sudo dnf install clang lld llvm compiler-rt make patch",
            "ID=arch\n": "sudo pacman -S clang lld llvm compiler-rt make patch",
            'ID="opensuse-tumbleweed"\nID_LIKE="opensuse suse"\n': "sudo zypper install clang lld llvm make patch",
        }
        for release, command in releases.items():
            assert LinuxToolchain.install(release) == f'Install Clang, lld, LLVM, Make and patch, such as with "{command}".', release
        assert LinuxToolchain.install("ID=solus\n") == "Install Clang, lld, LLVM, Make and patch with the package manager of this distribution."
        assert LinuxToolchain.install(None) == "Install Clang, lld, LLVM, Make and patch with the package manager of this distribution."

    def test_a_missing_tool_stops_the_build_with_the_install_command(self, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        monkeypatch.setattr(LinuxToolchain, "release", staticmethod(lambda: "ID=ubuntu\n"))
        monkeypatch.setattr(shutil, "which", lambda name: None if name == "ld.lld" else f"/usr/bin/{name}")
        with pytest.raises(MissingToolchainError) as raised:
            LinuxToolchain.compilers()
        assert (
            raised.value.message
            == 'The command "ld.lld" was not found. Linux builds compile with Clang, link with lld, build OpenSSL with Make and patch their dependencies with patch. Install Clang, lld, LLVM, Make and patch, such as with "sudo apt install clang lld llvm libclang-rt-dev make patch".'
        )

    def test_a_linux_build_compiles_with_clang_and_other_systems_with_their_own_compiler(self, monkeypatch):
        monkeypatch.setattr(shutil, "which", lambda name: f"/usr/bin/{name}")
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        compilers = LinuxToolchain.compilers()
        assert compilers == (Path("/usr/bin/clang"), Path("/usr/bin/clang++"))
        assert LinuxToolchain.cmake_options(compilers) == ["-DCMAKE_C_COMPILER=/usr/bin/clang", "-DCMAKE_CXX_COMPILER=/usr/bin/clang++"]
        for system in ("macos", "windows"):
            monkeypatch.setattr(Host, "system", staticmethod(lambda system=system: system))
            assert LinuxToolchain.compilers() is None
            assert LinuxToolchain.cmake_options(None) == []
