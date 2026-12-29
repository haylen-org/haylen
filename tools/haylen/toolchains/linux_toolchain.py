from pathlib import Path
from typing import ClassVar

from haylen.core.host import Host
from haylen.core.process import Process
from haylen.model.tool_status import ToolStatus
from haylen.toolchains.path_tool import PathTool


class LinuxToolchain:
    """The one toolchain of Linux builds, which compiles the engine, its SDK and every app: Clang with its sanitizers, lld, which links every program, the archiver of LLVM, which archives the intermediate code of Release builds, GNU Make, which runs the build of OpenSSL, and GNU patch, which applies the patches of the dependencies. The tooling finds them on the path and never installs them, and every problem names the command of the package manager of this distribution that installs them. The check of the warnings of GCC compiles with GCC instead and names its compilers itself."""

    OS_RELEASE = Path("/etc/os-release")
    # The command that installs Clang with its sanitizer runtimes, lld, the tools of LLVM, GNU Make and GNU patch, for each family of distributions by the `ID` and `ID_LIKE` of `/etc/os-release`.
    COMMANDS: ClassVar[dict[str, str]] = {
        "debian": "sudo apt install clang lld llvm libclang-rt-dev make patch",
        "fedora": "sudo dnf install clang lld llvm compiler-rt make patch",
        "arch": "sudo pacman -S clang lld llvm compiler-rt make patch",
        "suse": "sudo zypper install clang lld llvm make patch",
    }
    FAMILIES: ClassVar[dict[str, str]] = {"debian": "debian", "ubuntu": "debian", "fedora": "fedora", "rhel": "fedora", "centos": "fedora", "arch": "arch", "suse": "suse", "opensuse": "suse"}
    CLANG = "clang"
    CLANGXX = "clang++"
    LLD = "ld.lld"
    ARCHIVER = "llvm-ar"
    MAKE = "make"
    PATCH = "patch"
    OBJCOPY = "llvm-objcopy"
    NM = "llvm-nm"

    @staticmethod
    def install(release: str | None) -> str:
        """The sentence that says how to install the toolchain on the distribution that the text of `/etc/os-release` names."""
        command = LinuxToolchain.command(release)
        if command is None:
            return "Install Clang, lld, LLVM, Make and patch with the package manager of this distribution."
        return f'Install Clang, lld, LLVM, Make and patch, such as with "{command}".'

    @staticmethod
    def command(release: str | None) -> str | None:
        """The install command of the family of the distribution, by its own `ID` first and then by the families of its `ID_LIKE`."""
        fields: dict[str, str] = {}
        for line in (release or "").splitlines():
            key, _, value = line.partition("=")
            fields[key.strip()] = value.strip().strip("\"'")
        for name in [fields.get("ID", ""), *fields.get("ID_LIKE", "").split()]:
            family = LinuxToolchain.FAMILIES.get(name) or LinuxToolchain.FAMILIES.get(name.split("-")[0])
            if family is not None:
                return LinuxToolchain.COMMANDS[family]
        return None

    @staticmethod
    def release() -> str | None:
        try:
            return LinuxToolchain.OS_RELEASE.read_text(encoding="utf-8", errors="replace")
        except OSError:
            return None

    @staticmethod
    def tools() -> tuple[PathTool, ...]:
        hint = LinuxToolchain.install(LinuxToolchain.release())
        return tuple(
            PathTool(name, f"Linux builds compile with Clang, link with lld, build OpenSSL with Make and patch their dependencies with patch. {hint}")
            for name in (LinuxToolchain.CLANG, LinuxToolchain.CLANGXX, LinuxToolchain.LLD, LinuxToolchain.ARCHIVER, LinuxToolchain.MAKE, LinuxToolchain.PATCH)
        )

    @staticmethod
    def statuses(process: Process) -> tuple[ToolStatus, ...]:
        return tuple(tool.status(process) for tool in LinuxToolchain.tools())

    @staticmethod
    def tool(name: str) -> Path:
        """One tool of LLVM on the path, such as `llvm-objcopy`, which the prebuilt engine parts of plugins need besides the tools of every Linux build, failing with the command that installs the toolchain."""
        hint = LinuxToolchain.install(LinuxToolchain.release())
        return PathTool(name, f"Prebuilt engine parts of Linux are made with the tools of LLVM. {hint}").require()

    @staticmethod
    def compilers() -> tuple[Path, Path] | None:
        """The C and C++ compilers of a build of this machine on Linux, once every tool of the toolchain is on the path, and nothing on other systems, whose builds take the compiler of the system."""
        if Host.system() != "linux":
            return None
        clang, clangxx, *_ = (tool.require() for tool in LinuxToolchain.tools())
        return clang, clangxx

    @staticmethod
    def cmake_options(compilers: tuple[Path, Path] | None) -> list[str]:
        if compilers is None:
            return []
        c, cxx = compilers
        return [f"-DCMAKE_C_COMPILER={c.as_posix()}", f"-DCMAKE_CXX_COMPILER={cxx.as_posix()}"]
