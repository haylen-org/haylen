from pathlib import Path

from haylen.core.host import Host
from haylen.toolchains.linux_toolchain import LinuxToolchain
from haylen.toolchains.windows_toolchain import WindowsToolchain


class HostToolchain:
    """The compilers of the CMake trees that build for this machine: Clang of the Linux toolchain on Linux, MSVC of the developer environment of Visual Studio on Windows, and on macOS the compilers of Xcode that CMake finds itself. The trees name them by their paths, so whatever else the path holds never compiles a build."""

    @staticmethod
    def compilers() -> tuple[Path, Path] | None:
        """The C and C++ compilers of a build of this machine, or nothing on macOS."""
        if Host.system() == "windows":
            return WindowsToolchain.compilers()
        return LinuxToolchain.compilers()

    @staticmethod
    def cmake_options(compilers: tuple[Path, Path] | None) -> list[str]:
        """The options that name the compilers of a tree, with the tools of the Windows SDK on Windows."""
        if compilers is None:
            return []
        c, cxx = compilers
        return [f"-DCMAKE_C_COMPILER={c.as_posix()}", f"-DCMAKE_CXX_COMPILER={cxx.as_posix()}", *WindowsToolchain.cmake_options()]
