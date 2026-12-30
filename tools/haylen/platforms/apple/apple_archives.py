from pathlib import Path

from haylen.core.tooling_context import ToolingContext


class AppleArchives:
    """The static libraries that the CMake project of an engine part or of a native library builds for one architecture: the library of the target and those that it links, such as the parser of a format, which stand beside it in the folder of the outputs. A static library holds the objects of its own target alone, so whoever links it takes the others too."""

    @staticmethod
    def linked(library: Path) -> list[Path]:
        """The static libraries beside the library of a target, in the order of their names. One that the target no longer links adds nothing, since the linker takes from it only the objects that something calls."""
        return sorted(path for path in library.parent.glob("*.a") if path != library)

    @staticmethod
    def join(context: ToolingContext, library: Path) -> Path:
        """Joins the library of a target with those that it links into one file, or returns the library of a target that links none."""
        linked = AppleArchives.linked(library)
        if not linked:
            return library
        joined = library.parent / "joined" / library.name
        joined.parent.mkdir(exist_ok=True)
        context.process.run(["xcrun", "libtool", "-static", "-no_warning_for_no_symbols", "-o", joined, library, *linked])
        return joined
