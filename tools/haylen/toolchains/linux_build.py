from collections.abc import Mapping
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
        return [] if self.toolchain is None else [f"-DCMAKE_TOOLCHAIN_FILE={self.toolchain.as_posix()}"]

    def environment(self, context: ToolingContext) -> Mapping[str, str] | None:
        """The environment of the configure, which names the compilers in `CC` and `CXX`, since CMake reads there only the languages of the project and warns about a compiler that an option names for a language that the project lacks."""
        if self.compilers is None:
            return None
        c, cxx = self.compilers
        return {**context.environment, "CC": c.as_posix(), "CXX": cxx.as_posix()}
