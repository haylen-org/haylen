from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.native.linked_archives import LinkedArchives


class AppleArchives:
    """Joins the static library of a target with those that it links into one file with `libtool`, since Xcode links the one file that it is given."""

    @staticmethod
    def join(context: ToolingContext, library: Path) -> Path:
        """Joins the libraries of one architecture, or returns the library of a target that links none."""
        linked = LinkedArchives.of(library)
        if not linked:
            return library
        joined = library.parent / "joined" / library.name
        joined.parent.mkdir(exist_ok=True)
        context.process.run(["xcrun", "libtool", "-static", "-no_warning_for_no_symbols", "-o", joined, library, *linked])
        return joined
