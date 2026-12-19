import os
from collections.abc import Mapping
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.model.tool_status import ToolStatus


class WindowsToolchain:
    """The one toolchain of Windows builds, MSVC of the developer environment of Visual Studio, which compiles the engine, its SDK and every app. The developer prompt names the folder of its tools and the processors it compiles on and for, and the tooling hands CMake the `cl.exe` of that folder and the resource compiler and manifest tool of its Windows SDK by their paths, so no other compiler that the path names first, such as the GCC that Strawberry Perl brings with its Perl, builds the engine."""

    COMPILER = "cl"
    TOOLS = "VCToolsInstallDir"
    SDK_TOOLS = "WindowsSdkVerBinPath"
    # The tools of the Windows SDK that link a program: the resource compiler, which compiles the manifest and the version resource, and the manifest tool, by the CMake variables that name them.
    SDK_PROGRAMS: ClassVar[dict[str, str]] = {"CMAKE_RC_COMPILER": "rc", "CMAKE_MT": "mt"}
    HOST_ARCHITECTURE = "VSCMD_ARG_HOST_ARCH"
    TARGET_ARCHITECTURE = "VSCMD_ARG_TGT_ARCH"
    # The processors of this machine in the words of the developer prompt.
    ARCHITECTURES: ClassVar[dict[str, str]] = {"x86_64": "x64", "arm64": "arm64"}
    PROMPT = 'Run the command from a "Developer PowerShell" or "Developer Command Prompt" of Visual Studio with the C++ workload, which sets up MSVC.'

    @staticmethod
    def compiler(environment: Mapping[str, str]) -> Path:
        """The `cl.exe` of the developer environment, which compiles for the processor of this machine, or a sentence that says how to set the environment up."""
        tools = environment.get(WindowsToolchain.TOOLS)
        host = environment.get(WindowsToolchain.HOST_ARCHITECTURE)
        target = environment.get(WindowsToolchain.TARGET_ARCHITECTURE)
        if not tools or not host or not target:
            raise MissingToolchainError(f"Windows builds compile with MSVC, and this shell has no developer environment of Visual Studio. {WindowsToolchain.PROMPT}")

        wanted = WindowsToolchain.ARCHITECTURES.get(Host.architecture(), Host.architecture())
        if target.lower() != wanted:
            raise MissingToolchainError(
                f'The developer environment of Visual Studio compiles for "{target}", and the builds of this machine are for "{wanted}". Open the developer prompt for "{wanted}", such as with "-arch={wanted}".'
            )
        # The developer prompt ends the folder with a separator.
        compiler = Path(tools.rstrip("\\/")) / "bin" / f"Host{host.lower()}" / target.lower() / Host.executable(WindowsToolchain.COMPILER)
        if not compiler.is_file():
            raise MissingToolchainError(f"The developer environment of Visual Studio names the compiler `{compiler}`, which does not exist. Repair the C++ workload of Visual Studio.")
        return compiler

    @staticmethod
    def sdk_programs(environment: Mapping[str, str]) -> dict[str, Path]:
        """The resource compiler and the manifest tool of the Windows SDK that the developer environment names, which run on the processor of this machine, by the CMake variables that name them."""
        tools = environment.get(WindowsToolchain.SDK_TOOLS)
        host = environment.get(WindowsToolchain.HOST_ARCHITECTURE)
        if not tools or not host:
            raise MissingToolchainError(
                f"Windows builds link with the Windows SDK, and this shell has no Windows SDK in its developer environment of Visual Studio. Add the Windows SDK to the C++ workload. {WindowsToolchain.PROMPT}"
            )

        # The developer prompt ends the folder with a separator.
        folder = Path(tools.rstrip("\\/")) / host.lower()
        programs = {variable: folder / Host.executable(name) for variable, name in WindowsToolchain.SDK_PROGRAMS.items()}
        for program in programs.values():
            if not program.is_file():
                raise MissingToolchainError(
                    f"The developer environment of Visual Studio names the tool `{program}` of the Windows SDK, which does not exist. Repair the Windows SDK of the C++ workload of Visual Studio."
                )
        return programs

    @staticmethod
    def cmake_options() -> list[str]:
        """The options that hand a tree of this machine the tools of the Windows SDK by their paths, as the compilers are, and nothing on other systems."""
        if Host.system() != "windows":
            return []
        return [f"-D{variable}={program.as_posix()}" for variable, program in WindowsToolchain.sdk_programs(os.environ).items()]

    @staticmethod
    def compilers() -> tuple[Path, Path] | None:
        """The C and C++ compilers of a build of this machine on Windows, which are the one `cl.exe` of the developer environment, and nothing on other systems."""
        if Host.system() != "windows":
            return None
        compiler = WindowsToolchain.compiler(os.environ)
        return compiler, compiler

    @staticmethod
    def status() -> ToolStatus:
        """Tells whether the developer environment names MSVC and the tools of its Windows SDK, with the version that the folder of its tools names, such as `MSVC/14.44.35207/bin/Hostx64/x64`."""
        try:
            compiler = WindowsToolchain.compiler(os.environ)
            WindowsToolchain.sdk_programs(os.environ)
        except MissingToolchainError as error:
            return ToolStatus(WindowsToolchain.COMPILER, ToolStatus.Role.HOST, None, None, error.message)
        return ToolStatus(WindowsToolchain.COMPILER, ToolStatus.Role.HOST, f"MSVC {compiler.parents[3].name}", compiler, None)
