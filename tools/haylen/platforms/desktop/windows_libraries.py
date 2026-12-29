from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.native.pe_file import PeFile


class WindowsLibraries:
    """The DLLs that the executables and the libraries of a Windows app need before they start: each one lies beside the file that needs it or beside the executable of the app, whose folder Windows searches first, or it is a part of Windows itself. Windows of this machine tells what is its own: the DLL lies in its system folder and its version carries the product name of Windows or the mark of the builds of Windows, since the installers of other products, such as the one of the C++ runtime, write into that folder too."""

    # The names of sets of functions of Windows, which its loader leads to the DLLs that hold them.
    API_SETS = ("api-ms-win-", "ext-ms-")
    # Some parts of Windows, such as `wininet.dll`, `urlmon.dll` and `icu.dll`, name another product, and every version that Windows builds names its build.
    PRODUCT = "Microsoft® Windows® Operating System".encode("utf-16-le")
    BUILD = "(WinBuild.".encode("utf-16-le")

    def __init__(self, system: Path) -> None:
        self.system = system
        self.known: dict[str, bool] = {}

    @staticmethod
    def of(environment: Mapping[str, str]) -> WindowsLibraries:
        return WindowsLibraries(Path(environment.get("SystemRoot", "C:\\Windows")) / "System32")

    def missing(self, folder: Path) -> dict[str, list[str]]:
        """The DLLs that a computer with the app and Windows alone lacks, each with the files of the folder of the app that need it."""
        files = sorted(path for path in folder.rglob("*") if path.suffix.lower() in (".exe", ".dll") and path.is_file())
        beside = {place: {path.name.lower() for path in files if path.parent == place} for place in {folder, *(path.parent for path in files)}}
        lacking: dict[str, list[str]] = {}
        for path in files:
            # Windows looks beside the program that runs, so a helper executable in a folder of its own finds nothing beside the executable of the app.
            shipped = beside[path.parent] | (beside[folder] if path.suffix.lower() == ".dll" else set())
            for name in PeFile.read(path).imports():
                if name.lower() not in shipped and not self.is_of_windows(name.lower()):
                    lacking.setdefault(name, []).append(path.relative_to(folder).as_posix())
        return lacking

    def is_of_windows(self, name: str) -> bool:
        if name.startswith(WindowsLibraries.API_SETS):
            return True
        if name not in self.known:
            self.known[name] = WindowsLibraries.is_built_by_windows(self.system / name)
        return self.known[name]

    @staticmethod
    def is_built_by_windows(path: Path) -> bool:
        if not path.is_file():
            return False
        try:
            return any(WindowsLibraries.PRODUCT in version or WindowsLibraries.BUILD in version for version in PeFile.read(path).resources(PeFile.VERSION))
        except DamagedFileError:
            return False
