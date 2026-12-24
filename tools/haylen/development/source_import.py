from collections.abc import Callable

from haylen.core.clock import Clock
from haylen.model.package_layout import PackageLayout


class SourceImport:
    """One import step of the watcher of the development server, such as the compilation of the shaders, which runs once the files that it reads changed. The first pass always runs it, since a file may be saved while the app builds, after the build imported it. The step starts only when the stamp of its files stayed the same for a moment, so it never reads a file that is still being written, and a second save within one tick of the clock of the file system lands before the step reads. A file that is saved while the step runs moves the stamp again, so the next pass runs the step again."""

    # Longer than a tick of the clock of the file systems of the desktops, by which two saves may carry one time.
    SETTLE_SECONDS = 0.05

    def __init__(self, clock: Clock, stamp: Callable[[PackageLayout], str], work: Callable[[], bool | None]) -> None:
        self.clock = clock
        self.stamp = stamp
        self.work = work
        self.imported: str | None = None

    def update(self, layout: PackageLayout) -> bool:
        """Runs the step when its files changed and returns whether its work asks the apps to resume."""
        current = self.stamp(layout)
        if current == self.imported:
            return False
        self.clock.sleep(SourceImport.SETTLE_SECONDS)
        if self.stamp(layout) != current:
            return False

        self.imported = current
        try:
            return bool(self.work())
        except OSError as error:
            # The next pass runs the step again. A source that goes away while the step reads it moved the stamp, and any other missing file is a failure of the step.
            self.imported = None
            if isinstance(error, FileNotFoundError) and self.stamp(layout) != current:
                return False
            raise
