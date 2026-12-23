import re
import tempfile
from collections.abc import Callable, Mapping, Sequence
from pathlib import Path
from typing import BinaryIO

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.tooling_context import ToolingContext


class UiTestRun:
    """Runs the tests of a built UI test runner, such as `xcodebuild test-without-building` or the instrumentation of Android, printing their output as it comes and returning its lines. The runner writes into a file that the run reads as it grows, which never blocks the run, so the run keeps two bounds while the runner prints nothing. The runner must start its first test within a bounded time, which a line of its output tells, so a runner that never connects, such as one that waits for a debugger, ends the run with a sentence that says so. A runner that prints nothing for longer than any test may run is stuck, such as xcodebuild while its test runner app hangs, since that app enforces the time of each test itself, so the run stops it and names the test it was running or the last test that ended. A run that answers the tests hands each line to `answer` as it comes, such as the request of a test to turn the emulator, which only the computer that runs the tests can serve. A runner of its own `session` ends with every process it started, such as the display and the bus that the tests of Linux run on."""

    START_SECONDS = 300
    # The longest that a runner may print nothing, longer than the 600 seconds that xcodebuild lets one test run before it ends the test, so a runner that stays silent past it is stuck.
    QUIET_SECONDS = 900
    # The time between two reads of the output while the runner prints nothing.
    POLL_SECONDS = 0.1
    # The bound of the end of a runner that the run kills.
    STOP_SECONDS = 10
    OUTPUT_FILE = "output.log"
    # The line of xcodebuild that starts a test suite.
    STARTED = re.compile(r"Test Suite .* started")
    # The lines of xcodebuild that start and end a test, which name it.
    TEST = re.compile(r"Test Case '-\[(?:\w+\.)?(?P<suite>\w+) (?P<test>\w+)\]' (?P<event>started|passed|failed|skipped)")
    # The lines of a runner that a requirement of the platform stopped, each with the sentence that says what the person does once to meet it.
    REQUIREMENTS = (
        (
            re.compile(r"Timed out while enabling automation mode"),
            'iOS runs UI tests on a device only once the person enabled UI Automation with the passcode of the device. Turn on "Enable UI Automation" in Settings > Developer on the device, which asks for the passcode once, and run the tests again.',
        ),
    )

    def __init__(self, context: ToolingContext, started: re.Pattern[str] = STARTED, answer: Callable[[str], None] | None = None, session: bool = False) -> None:
        self.context = context
        self.terminal = context.terminal
        self.started = started
        self.answer = answer
        self.session = session
        self.lines: list[str] = []
        self.pending = b""
        self.test: str | None = None
        self.running = False

    def run(self, command: Sequence[object], environment: Mapping[str, str], start_seconds: float = START_SECONDS, quiet_seconds: float = QUIET_SECONDS) -> list[str]:
        parts = [str(part) for part in command]
        self.lines = []
        self.pending = b""
        self.test = None
        self.running = False
        with tempfile.TemporaryDirectory(prefix="haylen-ui-tests-") as folder:
            output = Path(folder) / UiTestRun.OUTPUT_FILE
            with output.open("wb") as sink, output.open("rb") as source:
                process = self.context.process.spawn(parts, env=dict(environment), output=sink, session=self.session)
                try:
                    code = self.follow(process, source, start_seconds, quiet_seconds)
                except BaseException:
                    # A run that a bound ended, whose answer to a test failed, or that was interrupted, ends the runner instead of leaving it to run on.
                    process.kill()
                    process.wait(UiTestRun.STOP_SECONDS)
                    raise

        if code != 0:
            for pattern, requirement in UiTestRun.REQUIREMENTS:
                if any(pattern.search(line) for line in self.lines):
                    raise BuildError(requirement)
            raise BuildError(f'The command "{Path(parts[0]).name}" failed with exit code {code}, and its output above shows which UI tests failed.')
        return self.lines

    def follow(self, process: Child, source: BinaryIO, start_seconds: float, quiet_seconds: float) -> int:
        """Takes the lines of the output until the runner exits and returns its exit status, and stops at a bound that expired."""
        clock = self.context.clock
        began = clock.monotonic()
        heard = began
        started = False
        while True:
            # The exit is read before the output, so the output that the runner wrote before it exited is complete.
            code = process.poll()
            chunk = source.read()
            if chunk:
                heard = clock.monotonic()
                self.pending += chunk
                *complete, self.pending = self.pending.split(b"\n")
                for line in complete:
                    started = self.take(line) or started
            if code is not None:
                if self.pending:
                    self.take(self.pending)
                return code

            now = clock.monotonic()
            if not started and now - began > start_seconds:
                raise BuildError(
                    f"The UI test runner started no test within {start_seconds:g} seconds, so the run stopped it. The simulator or the device may be stuck: restart it and run the tests again."
                )
            if now - heard > quiet_seconds:
                raise BuildError(f"The UI test runner printed nothing for {quiet_seconds:g} seconds {self.moment()}, so the run stopped it. The output above shows its last step.")
            if not chunk:
                clock.sleep(UiTestRun.POLL_SECONDS)

    def take(self, raw: bytes) -> bool:
        """Prints a line of the output, keeps it and hands it to `answer`, and tells whether it starts the tests."""
        line = raw.decode("utf-8", errors="replace").rstrip("\r")
        test = UiTestRun.TEST.search(line)
        if test is not None:
            self.test = f"{test['suite']}.{test['test']}"
            self.running = test["event"] == "started"
        self.lines.append(line)
        self.terminal.verbatim(line)
        if self.answer is not None:
            self.answer(line)
        return self.started.search(line) is not None

    def moment(self) -> str:
        """Where the runner was when it went silent: in a test, after a test, or before any test."""
        if self.test is None:
            return "before it ran a test"
        if self.running:
            return f'while it ran the test "{self.test}"'
        return f'after the test "{self.test}" ended'
