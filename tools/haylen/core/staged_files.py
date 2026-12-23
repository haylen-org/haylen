import contextlib
import tempfile
from collections.abc import Iterator
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository


class StagedFiles:
    """Puts the files that a step writes in place at once, so whoever reads their folder at the same time, such as the watcher of the development server, finds the file before the step or the whole new one and never a part of it."""

    @staticmethod
    @contextlib.contextmanager
    def folder(results: Path) -> Iterator[Path]:
        """Gives a step an empty folder beside the folder of its results, on the same disk and outside what its readers list, and removes it with what is left in it once the step ends."""
        results.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=".staged-", dir=results.parent) as staged:
            yield Path(staged)

    @staticmethod
    def place(staged: Path, target: Path) -> None:
        """Moves a whole file over the one at its place."""
        target.parent.mkdir(parents=True, exist_ok=True)
        try:
            staged.replace(target)
        except PermissionError as error:
            raise BuildError(
                f"The file `{Repository.shown(target)}` could not be written, since another program holds it. Close what uses it, such as a running app or an editor, and save the source again."
            ) from error

    @staticmethod
    def write(target: Path, text: str, results: Path | None = None) -> None:
        """Writes a text as a UTF-8 file, which lies in the folder of the results of a step when `results` names it."""
        with StagedFiles.folder(results or target) as folder:
            staged = folder / target.name
            staged.write_text(text, encoding="utf-8")
            StagedFiles.place(staged, target)
