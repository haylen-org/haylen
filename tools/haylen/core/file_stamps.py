import contextlib
import hashlib
from collections.abc import Mapping
from pathlib import Path


class FileStamps:
    """Tells whether files changed without reading them, which a watcher asks twice a second of folders that may hold hundreds of megabytes."""

    @staticmethod
    def digest(files: Mapping[str, Path]) -> str:
        """Hashes the name, the size and the time of the last change of each file. A file that is not there adds nothing."""
        hashed = hashlib.sha256()
        for name, path in files.items():
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                hashed.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()
