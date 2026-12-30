from pathlib import Path

from haylen.core.folders import Folders
from haylen.core.tooling_context import ToolingContext
from haylen.native.c_library_check import CLibraryCheck


class DebianDependencies:
    """The packages of Debian that a `.deb` depends on: those of the system libraries that the app links, which `dpkg-shlibdeps` finds, those of the libraries that its plugins require, and the C library in the oldest version that the app runs on."""

    TOOL = "dpkg-shlibdeps"
    C_LIBRARY = "libc6"
    PREFIX = "shlibs:Depends="

    @staticmethod
    def find(context: ToolingContext, app: Path, libraries: Path, minimum: str, required: tuple[str, ...], scratch: Path) -> str:
        """The dependencies of the app of a folder with its own libraries, and the packages that its plugins require, in the form of the field `Depends`, found from an empty scratch folder."""
        # The tool runs only beside a file `debian/control`, which may be empty.
        Folders.remove(scratch)
        control = scratch / "debian" / "control"
        control.parent.mkdir(parents=True)
        control.touch()

        # The tables of Debian tie functions such as `sysconf` to a newer C library than the one that the app was linked with, for the sake of values that only newer headers name, so its version comes from the app.
        binaries = [path for path in sorted(app.rglob("*")) if CLibraryCheck.is_elf(path)]
        command = [DebianDependencies.TOOL, "-O", "--ignore-missing-info", f"-x{DebianDependencies.C_LIBRARY}", f"-l{libraries}", *(f"-e{path}" for path in binaries)]
        lines = context.process.capture(command, cwd=scratch).splitlines()
        found = next((line.removeprefix(DebianDependencies.PREFIX) for line in lines if line.startswith(DebianDependencies.PREFIX)), "")
        return ", ".join(part for part in (f"{DebianDependencies.C_LIBRARY} (>= {minimum})", found, *required) if part)
