from dataclasses import dataclass
from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.linux_sysroot import LinuxSysroot
from haylen.toolchains.linux_toolchain import LinuxToolchain


@dataclass(frozen=True)
class LinuxBuild:
    """What the CMake tree of a Linux program that ships builds with, the compilers of the Linux toolchain and the toolchain file of the sysroot, or nothing of both on the other systems. A tree of other compilers or of another sysroot starts again from nothing."""

    compilers: tuple[Path, Path] | None = None
    toolchain: Path | None = None

    @staticmethod
    def of(context: ToolingContext) -> LinuxBuild:
        return LinuxBuild(LinuxToolchain.compilers(), LinuxSysroot.toolchain(context))

    @property
    def options(self) -> list[str]:
        sysroot = [] if self.toolchain is None else [f"-DCMAKE_TOOLCHAIN_FILE={self.toolchain.as_posix()}"]
        return [*sysroot, *LinuxToolchain.cmake_options(self.compilers)]
