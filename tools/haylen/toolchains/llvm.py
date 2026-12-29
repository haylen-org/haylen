import re
import shutil
from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.model.tool_status import ToolStatus


class Llvm:
    """The LLVM tools of the fuzzers, of the coverage report and of the check of the rules of the code: a Clang that links libFuzzer, which the Clang of Xcode does not ship, from the folder that `--llvm` or `HAYLEN_LLVM` names or from a package manager, clang-tidy from the same folders or from the path, and the profile tools, which Xcode ships on macOS and the path holds elsewhere."""

    VARIABLE = "HAYLEN_LLVM"
    PACKAGE_FOLDERS = ("/opt/homebrew/opt/llvm/bin", "/usr/local/opt/llvm/bin")
    # The packages of Debian and Ubuntu install each version of LLVM into a folder of its own here, such as `llvm-21`.
    VERSIONED_ROOT = Path("/usr/lib")
    VERSIONED = re.compile(r"llvm-(\d+)")
    INSTALL = 'Install the LLVM of a package manager, such as "brew install llvm" or "apt install clang libclang-rt-dev", or name its "bin" folder with "--llvm" or "HAYLEN_LLVM".'

    @staticmethod
    def folders(requested: str | None, environment: Mapping[str, str]) -> list[Path]:
        named = [Path(folder) for folder in (requested, environment.get(Llvm.VARIABLE)) if folder]
        return named or [*(Path(folder) for folder in Llvm.PACKAGE_FOLDERS), *Llvm.versioned_folders(Llvm.VERSIONED_ROOT)]

    @staticmethod
    def versioned_folders(root: Path) -> list[Path]:
        """The `bin` folders of the versions of LLVM that the packages installed under a folder, the newest first."""
        versions = []
        for folder in root.glob("llvm-*") if root.is_dir() else []:
            match = Llvm.VERSIONED.fullmatch(folder.name)
            if match:
                versions.append((int(match.group(1)), folder / "bin"))
        return [folder for _, folder in sorted(versions, reverse=True)]

    @staticmethod
    def fuzzing_compilers(requested: str | None, environment: Mapping[str, str]) -> tuple[Path, Path]:
        """The Clang and Clang++ that link libFuzzer."""
        for folder in Llvm.folders(requested, environment):
            clang = folder / Host.executable("clang")
            clangxx = folder / Host.executable("clang++")
            if clang.is_file() and clangxx.is_file():
                return clang, clangxx
        raise MissingToolchainError(f"No Clang with libFuzzer was found. {Llvm.INSTALL}")

    @staticmethod
    def clang_tidy(requested: str | None, environment: Mapping[str, str]) -> Path:
        """The clang-tidy of the LLVM that the command, the environment or a package manager gives, or the one on the path."""
        for folder in Llvm.folders(requested, environment):
            tool = folder / Host.executable("clang-tidy")
            if tool.is_file():
                return tool
        found = None if requested else shutil.which("clang-tidy")
        if found is None:
            raise MissingToolchainError(f'The command "clang-tidy" was not found. {Llvm.INSTALL.replace("apt install clang libclang-rt-dev", "apt install clang-tidy")}')
        return Path(found)

    @staticmethod
    def library(context: ToolingContext) -> tuple[Path, list[str]]:
        """The library of the Clang on the path, which reads headers for the tooling, with the arguments that name its own headers and those of the system."""
        clang = shutil.which("clang")
        if clang is None:
            raise MissingToolchainError(f'The command "clang" was not found. {Llvm.INSTALL}')
        resources = Path(context.process.capture([clang, "-print-resource-dir"]).strip())
        folder = resources.parents[1]
        found = sorted([*folder.glob("libclang.dylib"), *folder.glob("libclang*.so*"), *folder.parent.glob("bin/libclang.dll")], key=lambda path: "cpp" in path.name)
        if not found or "cpp" in found[0].name:
            raise MissingToolchainError(f'The Clang of `{clang}` came without its library "libclang" in `{folder}`. {Llvm.INSTALL}')
        arguments = ["-resource-dir", str(resources)]
        if Host.system() == "macos":
            arguments += ["-isysroot", context.process.capture(["xcrun", "--show-sdk-path"]).strip()]
        return found[0], arguments

    @staticmethod
    def tool(name: str, context: ToolingContext) -> Path:
        """A profile tool, such as `llvm-profdata` or `llvm-cov`."""
        if Host.system() == "macos":
            return Path(context.process.capture(["xcrun", "--find", name]).strip())
        found = shutil.which(name)
        if found is None:
            raise MissingToolchainError(f'The LLVM tool "{name}" was not found. Install LLVM and add its folder to "PATH" to measure coverage.')
        return Path(found)

    @staticmethod
    def status(environment: Mapping[str, str]) -> ToolStatus:
        try:
            _, clangxx = Llvm.fuzzing_compilers(None, environment)
        except MissingToolchainError as error:
            return ToolStatus(name="Clang with libFuzzer", role=ToolStatus.Role.HOST, version=None, path=None, problem=error.message)
        return ToolStatus(name="Clang with libFuzzer", role=ToolStatus.Role.HOST, version=None, path=clangxx, problem=None)
