import json
import re
import threading
from collections.abc import Iterable, Sequence
from typing import IO

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext


class UnifiedLog:
    """Relays what the engine of an app process writes to the unified log of Apple platforms while the block runs, and keeps the errors it logged, which fill as they arrive. The engine logs under the bundle identifier of the app as the subsystem and the category `haylen`. The prefix runs `log` inside a simulator."""

    CATEGORY = "haylen"
    # A record of the engine carries its time and its level before its message, while the unified log has no type for a warning and takes the type of an error for it, so the level comes from the record.
    RECORD = re.compile(r"\[[^\]]*\] \[(?P<level>[a-z]+)\] ")
    WARNINGS = ("warning",)
    ERRORS = ("error", "critical")
    # Events reach the stream a moment after the app writes them, so the last lines of an app that ended still arrive within this time.
    GRACE_SECONDS = 1.0
    # The stream names its filter on its first line at once, so a stream that has not named it within this time does not start.
    READY_SECONDS = 30
    # The bound of the end of the stream once it was asked to end.
    STOP_SECONDS = 10

    def __init__(self, context: ToolingContext, executable: str, prefix: Sequence[object]) -> None:
        self.context = context
        self.executable = executable
        self.prefix = [str(part) for part in prefix]
        self.errors: list[str] = []
        self.ready = threading.Event()
        self.stream: Child | None = None

    def __enter__(self) -> list[str]:
        predicate = f'process == "{self.executable}" AND category == "{UnifiedLog.CATEGORY}"'
        command = [*self.prefix, "log", "stream", "--style", "ndjson", "--level", "debug", "--predicate", predicate]
        self.stream = self.context.process.spawn(command, errors=Child.Errors.SHOWN)
        threading.Thread(target=self.follow, args=(self.stream.output,), daemon=True).start()
        # The stream names its filter on the first line and delivers events from then on, so the app starts after that line.
        if not self.ready.wait(UnifiedLog.READY_SECONDS):
            self.stream.stop(UnifiedLog.STOP_SECONDS)
            raise BuildError(f'The command "log stream" did not start within {UnifiedLog.READY_SECONDS} seconds, so the log of the app cannot be followed.')
        return self.errors

    def __exit__(self, *_: object) -> None:
        self.context.clock.sleep(UnifiedLog.GRACE_SECONDS)
        self.stream.stop(UnifiedLog.STOP_SECONDS)

    def follow(self, lines: IO[str]) -> None:
        """Reads the line that names the filter of the stream, tells that the stream is ready, and relays its events."""
        lines.readline()
        self.ready.set()
        UnifiedLog.relay(lines, self.errors, self.context.terminal)

    @staticmethod
    def relay(lines: Iterable[str], errors: list[str], terminal: Terminal) -> None:
        """Prints the message of every event of a stream in the `ndjson` style, with warnings and errors on the error output like the engine on a desktop, and keeps the errors. The level of an event is the level of its record, and a line without one, such as what a script prints, is neither."""
        for line in lines:
            try:
                event = json.loads(line)
            except json.JSONDecodeError:
                terminal.verbatim(line.rstrip())
                continue
            message = event.get("eventMessage", "")
            record = UnifiedLog.RECORD.match(message)
            level = record["level"] if record else None
            if level in UnifiedLog.ERRORS:
                errors.append(message)
            terminal.verbatim(message, error=level in (*UnifiedLog.WARNINGS, *UnifiedLog.ERRORS))
