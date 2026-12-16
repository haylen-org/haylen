import re
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process


class SimulatorContentSize:
    """The text size of a simulator for its UI tests. XCUITest has no API for the content size category, and a runner inside a simulator cannot run the tools of the Mac, so a test asks for a category with a line of its output, which `answer` reads, and the run sets it with "xcrun simctl ui", which the running apps hear as they hear the change in Settings. The run then writes the name of the category into a file that the test reads, since the runner of a simulator reads the files of this Mac. It gives the simulator back the category it had before the first request when the test asks for it or the run ends, and empties the file."""

    # The longest that one command of "xcrun simctl ui" runs before the run stops it.
    TIMEOUT_SECONDS = 30

    # The line of a test that asks for a content size category by the name that "xcrun simctl ui" gives it, which "setContentSize" of the tests writes.
    REQUEST = re.compile(r"HaylenContentSize: (\S+)$")
    # The line of a test that asks for the category of the simulator back, which the end of the test writes.
    RESTORE = re.compile(r"HaylenRestoreContentSize$")
    # The content size categories of "xcrun simctl ui", from the smallest to the largest.
    SIZES = (
        "extra-small",
        "small",
        "medium",
        "large",
        "extra-large",
        "extra-extra-large",
        "extra-extra-extra-large",
        "accessibility-medium",
        "accessibility-large",
        "accessibility-extra-large",
        "accessibility-extra-extra-large",
        "accessibility-extra-extra-extra-large",
    )

    def __init__(self, process: Process, udid: str, status: Path) -> None:
        self.process = process
        self.udid = udid
        self.status = status
        self.original: str | None = None
        self.status.write_text("", encoding="utf-8")

    def answer(self, line: str) -> None:
        """Sets the category or gives the simulator back its own when the line asks for it."""
        text = line.strip()
        request = SimulatorContentSize.REQUEST.search(text)
        if request is not None:
            self.change(request[1])
            return

        if SimulatorContentSize.RESTORE.search(text) is not None:
            self.restore()

    def change(self, size: str) -> None:
        if size not in SimulatorContentSize.SIZES:
            names = ", ".join(f'"{name}"' for name in SimulatorContentSize.SIZES)
            raise BuildError(f'A UI test asks for the content size "{size}", which simulators do not have. Name one of {names}.')
        if self.original is None:
            self.original = self.current()
        self.process.run(self.command(size), seconds=SimulatorContentSize.TIMEOUT_SECONDS)
        self.status.write_text(size, encoding="utf-8")

    def current(self) -> str:
        """The category that the simulator has, which the run gives it back."""
        size = self.process.capture(self.command(), seconds=SimulatorContentSize.TIMEOUT_SECONDS).strip()
        if size not in SimulatorContentSize.SIZES:
            raise BuildError(f'The simulator reports the content size "{size}", so a UI test cannot change its text size, which the run would not know how to give back.')
        return size

    def restore(self) -> None:
        """Gives the simulator the category it had before a test changed it, and empties the file of the test."""
        if self.original is not None:
            self.process.run(self.command(self.original), seconds=SimulatorContentSize.TIMEOUT_SECONDS)
            self.original = None
        self.status.write_text("", encoding="utf-8")

    def settle(self, device: str) -> None:
        """Gives the simulator with the name the category it had before a test changed it as the run ends, which never raises, so it never hides how the run ended, and empties the file of the test."""
        if self.original is not None:
            left = f'The simulator "{device}" keeps the content size "{self.status.read_text(encoding="utf-8")}". Give it back its own with "xcrun simctl ui {self.udid} content_size {self.original}".'
            self.process.settle(self.command(self.original), seconds=SimulatorContentSize.TIMEOUT_SECONDS, left=left)
            self.original = None
        self.status.write_text("", encoding="utf-8")

    def command(self, size: str | None = None) -> list[str]:
        """The command that reads the category of the simulator, or sets it to the size."""
        command = ["xcrun", "simctl", "ui", self.udid, "content_size"]
        return command if size is None else [*command, size]
