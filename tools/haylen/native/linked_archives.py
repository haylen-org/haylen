from pathlib import Path


class LinkedArchives:
    """The static libraries that the CMake project of an engine part or of a native library builds beside the library of its target, such as the parser of a format that the part calls. A static library holds the objects of its own target alone, so whoever links it takes the others too."""

    @staticmethod
    def of(library: Path) -> list[Path]:
        """The static libraries beside the library of a target, in the order of their names. One that the target no longer links adds nothing, since the linker takes from it only the objects that something calls."""
        return sorted(path for path in library.parent.glob("*.a") if path != library)
