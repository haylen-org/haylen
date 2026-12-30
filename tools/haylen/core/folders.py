import shutil
from collections.abc import Collection
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository


class Folders:
    """Checks the folders that a command creates, and removes the folders and files that a step makes again or no longer needs, such as build trees and staging folders, which may not exist yet."""

    @staticmethod
    def require_new(folder: Path) -> None:
        """Stops a command that creates a folder where a file or a folder with files lies."""
        if folder.exists() and not folder.is_dir():
            raise InvalidOptionError(f"The path `{Repository.shown(folder)}` is a file. Name a new folder or an empty one.")
        if folder.exists() and any(folder.iterdir()):
            raise InvalidOptionError(f"The folder `{Repository.shown(folder)}` already exists and is not empty. Name a new folder or an empty one.")

    @staticmethod
    def remove(folder: Path) -> None:
        """Removes a folder and everything in it. A file that stays, such as one that a running app or an editor holds, stops the command, since the next steps would build on what the folder held before."""
        if not folder.exists() and not folder.is_symlink():
            return
        try:
            shutil.rmtree(folder)
        except OSError as error:
            staying = Path(error.filename) if error.filename else folder
            reason = error.strerror or str(error)
            raise BuildError(
                f"The folder `{Repository.shown(folder)}` could not be removed, since `{Repository.shown(staying)}` stays: {reason}. Close what uses it, such as a running app or an editor, and try again."
            ) from error

    @staticmethod
    def keep_only(folder: Path, files: Collection[str]) -> None:
        """Deletes every file of a folder whose path inside it is not among the given ones, and the folders that hold nothing any more."""
        for path in sorted(folder.rglob("*"), reverse=True) if folder.is_dir() else []:
            if path.is_dir() and not path.is_symlink():
                if not any(path.iterdir()):
                    path.rmdir()
            elif path.relative_to(folder).as_posix() not in files:
                path.unlink()

    @staticmethod
    def write_changed(path: Path, text: str) -> None:
        """Writes a text file only when it changes, so its time tells who watches it when it did."""
        if path.is_file() and path.read_text(encoding="utf-8") == text:
            return
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
