import hashlib
import os
import threading
from collections.abc import Iterator
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from haylen.core.clock import Clock
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal


class EngineRevision:
    """The revision of the engine sources of this checkout, a hash of every file that reaches an SDK, which tells the SDKs that were built from them. One command reads the sources once, however many of its parts ask, so all of them mean the same sources."""

    # Engine files that never reach an SDK, so editing them keeps the SDKs current.
    SKIPPED = frozenset({"tests", "bench", "build", ".cxx", ".gradle", ".kotlin", ".DS_Store"})
    # The files that are read at once, since most of the time of so many small files goes into opening them, above all where a virus scanner checks each one, and those that wait for the hash in memory.
    READS_AT_ONCE = 8
    READS_AHEAD = 64
    # The seconds of a read that a person waits for without wondering, after which the terminal says what takes so long, and those between two lines of its progress.
    QUIET_TIME = 2.0
    PROGRESS_TIME = 0.5

    def __init__(self, terminal: Terminal, clock: Clock, folder: Path = Repository.ENGINE) -> None:
        self.terminal = terminal
        self.clock = clock
        self.folder = folder
        self.lock = threading.Lock()
        self.revision: str | None = None

    def read(self) -> str:
        """Returns the revision, which the first call reads and every other one answers at once."""
        with self.lock:
            if self.revision is None:
                self.revision = self.hash_sources()
            return self.revision

    def hash_sources(self) -> str:
        digest = hashlib.sha256()
        paths = list(self.sources())
        started = self.clock.monotonic()
        told: float | None = None
        with ThreadPoolExecutor(EngineRevision.READS_AT_ONCE) as reads:
            contents = reads.map(Path.read_bytes, paths, buffersize=EngineRevision.READS_AHEAD)
            for index, (path, content) in enumerate(zip(paths, contents, strict=True)):
                digest.update(path.relative_to(self.folder).as_posix().encode())
                digest.update(b"\0")
                digest.update(content)

                now = self.clock.monotonic()
                if now - started < EngineRevision.QUIET_TIME:
                    continue
                if told is None:
                    self.terminal.step(f"Reading the {len(paths)} source files of the engine, which tell whether an installed SDK is current")
                if told is None or now - told >= EngineRevision.PROGRESS_TIME:
                    told = now
                    self.terminal.progress(f"{index + 1} of {len(paths)} files")
        self.terminal.end_progress()
        return digest.hexdigest()

    def sources(self) -> Iterator[Path]:
        for folder, subfolders, files in os.walk(self.folder):
            subfolders[:] = sorted(name for name in subfolders if name not in EngineRevision.SKIPPED)
            for name in sorted(files):
                if name not in EngineRevision.SKIPPED:
                    yield Path(folder) / name
