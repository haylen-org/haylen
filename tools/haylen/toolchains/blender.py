import re
import shutil
from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.model.tool_status import ToolStatus


class Blender:
    """The Blender of this machine, an optional tool that converts the models of formats other than glTF into GLB files and exports GLB files into other formats, run without a window. The tooling finds it where `HAYLEN_BLENDER` names it, or where each system installs it: the app bundle on macOS, the folders of the Blender Foundation in Program Files on Windows and the command `blender` of the path on Linux."""

    VARIABLE = "HAYLEN_BLENDER"
    NAME = "Blender"
    MACOS = Path("/Applications/Blender.app/Contents/MacOS/Blender")
    # Where the installer of Windows puts each version, such as `Blender 4.5`, under the Program Files of the machine.
    WINDOWS_FOLDER = Path("Blender Foundation")
    # The oldest Blender whose importers and exporters the conversion scripts call, since Blender 4.2 brought the importers of STL and PLY that are part of Blender itself.
    MINIMUM = (4, 2)
    # The version that the first line of `--version` names, such as "4.5.3" in "Blender 4.5.3 LTS".
    VERSION = re.compile(r"Blender (\d+)\.(\d+)(?:\.(\d+))?")
    # Blender answers `--version` in a few seconds even on a cold disk, so the bound only tells a Blender that hangs from one that a busy machine starts slowly.
    VERSION_SECONDS = 120
    INSTALL = 'Install Blender from `https://www.blender.org/download/`, or name its program with "HAYLEN_BLENDER".'

    @staticmethod
    def find(environment: Mapping[str, str]) -> Path | None:
        """The program of Blender, from the variable first, then from the place where the system installs it."""
        named = environment.get(Blender.VARIABLE)
        if named:
            return Path(named) if Path(named).is_file() else None
        for candidate in Blender.candidates(environment):
            if candidate.is_file():
                return candidate
        found = shutil.which("blender", path=environment.get("PATH", ""))
        return Path(found) if found else None

    @staticmethod
    def candidates(environment: Mapping[str, str]) -> list[Path]:
        """The places where the installer of the system puts Blender, the newest version first on Windows."""
        if Host.system() == "macos":
            return [Blender.MACOS]
        if Host.system() != "windows":
            return []
        roots = [Path(environment[name]) for name in ("ProgramFiles", "ProgramW6432") if environment.get(name)]
        found = []
        for root in dict.fromkeys(roots):
            folder = root / Blender.WINDOWS_FOLDER
            versions = sorted(folder.glob("Blender*"), key=lambda path: Blender.folder_version(path.name), reverse=True) if folder.is_dir() else []
            found.extend(version / "blender.exe" for version in versions)
        return found

    @staticmethod
    def folder_version(name: str) -> tuple[int, ...]:
        """The version that the folder of an install names, such as `(4, 5)` for `Blender 4.5`, which orders the installs."""
        return tuple(int(part) for part in re.findall(r"\d+", name))

    @staticmethod
    def version(process: Process, program: Path) -> tuple[int, int, int]:
        """The version that Blender prints, or fails with what it printed."""
        answer = process.attempt([program, "--version"], seconds=Blender.VERSION_SECONDS)
        match = Blender.VERSION.search(answer.text)
        if answer.code != 0 or match is None:
            raise MissingToolchainError(f"The program `{program}` does not answer as Blender does. {Blender.INSTALL}")
        return (int(match.group(1)), int(match.group(2)), int(match.group(3) or 0))

    @staticmethod
    def require(process: Process, environment: Mapping[str, str]) -> Path:
        """The program of a Blender that is new enough, or fails with how to install one."""
        program, _ = Blender.checked(process, environment)
        return program

    @staticmethod
    def checked(process: Process, environment: Mapping[str, str]) -> tuple[Path, tuple[int, int, int]]:
        """The program and the version of a Blender that is new enough, or fails with how to install one."""
        found = Blender.find(environment)
        if found is None:
            raise MissingToolchainError(f"No Blender was found, which converts models of other formats than glTF. {Blender.INSTALL}")
        version = Blender.version(process, found)
        if version[:2] < Blender.MINIMUM:
            shown = ".".join(str(part) for part in version)
            oldest = ".".join(str(part) for part in Blender.MINIMUM)
            raise MissingToolchainError(f"The Blender at `{found}` is version {shown}, and the conversion of models needs Blender {oldest} or later. {Blender.INSTALL}")
        return found, version

    @staticmethod
    def status(process: Process, environment: Mapping[str, str]) -> ToolStatus:
        """What the doctor shows of Blender: its version and path, or the sentence that says how to install it."""
        try:
            found, version = Blender.checked(process, environment)
        except HaylenError as error:
            return ToolStatus(name=Blender.NAME, role=ToolStatus.Role.HOST, version=None, path=Blender.find(environment), problem=error.message)
        return ToolStatus(name=Blender.NAME, role=ToolStatus.Role.HOST, version=".".join(str(part) for part in version), path=found, problem=None)
