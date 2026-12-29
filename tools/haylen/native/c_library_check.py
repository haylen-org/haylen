from pathlib import Path

from haylen.core.repository import Repository
from haylen.core.version import Version
from haylen.model.verification_check import VerificationCheck
from haylen.native.elf_file import ElfFile


class CLibraryCheck:
    """The check that the executables and the libraries of a Linux app start on every distribution that the app supports: none of them needs a newer glibc than the oldest one of the app."""

    MAGIC = b"\x7fELF"
    PREFIX = "GLIBC_"
    # The number of the symbols of a file that a failed check lists.
    LISTED_SYMBOLS = 3

    @staticmethod
    def verify(folder: Path, minimum: str, source: str) -> VerificationCheck:
        """Checks every executable and library of the folder of an app against the oldest glibc that the app runs on."""
        newer = []
        for path in sorted(folder.rglob("*")):
            need = CLibraryCheck.newest(ElfFile.read(path)) if CLibraryCheck.is_elf(path) else None
            if need is not None and Version.parse(need[0]) > Version.parse(minimum):
                newer.append((path, *need))
        if not newer:
            return VerificationCheck.passed("cLibrary", f"The app starts on every distribution with glibc {minimum} or newer.", source)

        listed = " and ".join(f"`{Repository.shown(path)}` needs glibc {version}{CLibraryCheck.symbols(names)}" for path, version, names in newer)
        needed = max((version for _, version, _ in newer), key=Version.parse)
        detail = f'The app runs on glibc {minimum} and newer, while {listed}. Ship a build of it for an older distribution, or set "platforms.linux.minimumSystemVersion" of "haylen.json" to "{needed}", which leaves the older distributions out.'
        return VerificationCheck.failed("cLibrary", detail, source)

    @staticmethod
    def is_elf(path: Path) -> bool:
        if path.is_symlink() or not path.is_file():
            return False
        with path.open("rb") as file:
            return file.read(len(CLibraryCheck.MAGIC)) == CLibraryCheck.MAGIC

    @staticmethod
    def newest(file: ElfFile) -> tuple[str, list[str]] | None:
        """The newest glibc that a file needs with the symbols that need it, or nothing for a file that needs none."""
        needed = {version: names for version, names in file.needed_versions(CLibraryCheck.PREFIX).items() if Version.is_valid(version)}
        if not needed:
            return None
        newest = max(needed, key=Version.parse)
        return newest, needed[newest]

    @staticmethod
    def symbols(names: list[str]) -> str:
        if not names:
            return ""
        return f" for {', '.join(f'"{name}"' for name in sorted(names)[: CLibraryCheck.LISTED_SYMBOLS])}"
