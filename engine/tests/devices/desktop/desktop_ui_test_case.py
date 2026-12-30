import os
import subprocess
import time
from abc import ABC, abstractmethod
from collections.abc import Callable
from pathlib import Path

import pytest


class DesktopUiTestCase(ABC):
    """What the UI tests of a Haylen app share on every desktop, which the `HaylenUiTestCase` of each system completes. The command "haylen app test <app>" builds the app and names its executable in `HAYLEN_UI_APP`, and each test starts it again with the launch arguments of its class and ends it afterwards. The GUIs of the app expose their components through the accessibility tree of the system, each element named by the text it shows, which the tests find it by."""

    TIMEOUT = 60.0
    POLL = 0.25

    # The options of the player that come before the launch arguments, such as the link that opens the app.
    options: tuple[str, ...] = ()
    launch_arguments: tuple[str, ...] = ()

    def setup_method(self) -> None:
        self.connect()
        # Pytest names the running test there as "file.py::Class::test (setup)".
        self.test = "-".join(os.environ["PYTEST_CURRENT_TEST"].split(" ")[0].split("::")[1:])
        arguments = ["--", *self.launch_arguments] if self.launch_arguments else []
        output = Path(os.environ["HAYLEN_UI_OUTPUT"])
        output.mkdir(parents=True, exist_ok=True)
        with (output / f"{self.test}-log.txt").open("wb") as log:
            self.process = subprocess.Popen([self.executable(), *self.options, *arguments], env=self.environment(), stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT)
        try:
            self.window = self.wait_for_window()
        except BaseException:
            # The app ends here when its window never shows, since pytest runs no teardown after a setup that failed.
            self.teardown_method()
            raise

    def teardown_method(self) -> None:
        if self.process.poll() is None:
            self.process.terminate()
            self.process.wait(DesktopUiTestCase.TIMEOUT)

    def executable(self) -> Path:
        """The executable that each test starts, the one of the app that the command built. A test class that needs the app with another "haylen.json" returns the one of a copy of the folder of the app."""
        built = os.environ.get("HAYLEN_UI_APP")
        assert built, 'Run the UI tests with "haylen app test <app>", which names the app they drive.'
        return Path(built)

    def environment(self) -> dict[str, str]:
        """The environment that each test starts the app with, the one of the run."""
        return dict(os.environ)

    @abstractmethod
    def connect(self) -> None:
        """Reaches the accessibility tree and the input of the system before the app starts."""

    @abstractmethod
    def find_window(self):
        """The element of the window of the app, or None while the accessibility tree does not list it."""

    @abstractmethod
    def element(self, name: str):
        """The first element of the window of the app whose name is the text, or None."""

    @abstractmethod
    def names(self) -> list[str]:
        """The names of the elements of the window that have one, in the order of the tree."""

    @abstractmethod
    def has_focus(self, element) -> bool:
        """Whether the element holds the keyboard focus."""

    @abstractmethod
    def save_screenshot(self, name: str) -> None:
        """Saves a picture of the window of the app, named after the text, in the folder of the screenshots of the run."""

    @abstractmethod
    def click(self, name: str) -> None:
        """Clicks the middle of the element with the name, as the mouse of a person does."""

    def fail(self, message: str) -> None:
        """Fails the test with the message and keeps a picture of the window beside the log of the app, which show what the app did instead."""
        try:
            self.save_screenshot(f"failed-{self.test}")
        finally:
            pytest.fail(message)

    def wait_until(self, message: str, condition: Callable[[], bool], timeout: float = TIMEOUT) -> None:
        """Checks the condition four times a second until it holds, and fails with the message when it never does."""
        deadline = time.monotonic() + timeout
        while not condition():
            if time.monotonic() >= deadline:
                self.fail(message)
            assert self.process.poll() is None, f"The app ended with the status {self.process.returncode} while the test waited. {message}"
            time.sleep(DesktopUiTestCase.POLL)

    def wait_for_window(self):
        """The element of the window of the app, once the accessibility tree lists it."""
        deadline = time.monotonic() + DesktopUiTestCase.TIMEOUT
        while True:
            window = self.find_window()
            if window is not None:
                return window
            assert self.process.poll() is None, f"The app ended with the status {self.process.returncode} before its window showed."
            assert time.monotonic() < deadline, f"The app shows no window after {DesktopUiTestCase.TIMEOUT:g} seconds."
            time.sleep(DesktopUiTestCase.POLL)

    def wait_for(self, name: str, timeout: float = TIMEOUT):
        """Waits until the window of the app shows an element with the name, and returns it."""
        deadline = time.monotonic() + timeout
        while True:
            element = self.element(name)
            if element is not None:
                return element
            assert self.process.poll() is None, f'The app ended with the status {self.process.returncode} while the test waited for "{name}".'
            if time.monotonic() >= deadline:
                self.fail(f'The app shows no "{name}" after {timeout:g} seconds. It shows {self.describe()}.')
            time.sleep(DesktopUiTestCase.POLL)

    def wait_for_start(self, prefix: str, timeout: float = TIMEOUT) -> str:
        """Waits until the window of the app shows an element whose name starts with the text, such as the line of a check that ends with a value the test does not know, and returns its name."""
        deadline = time.monotonic() + timeout
        while True:
            found = next((name for name in self.names() if name.startswith(prefix)), None)
            if found is not None:
                return found
            assert self.process.poll() is None, f'The app ended with the status {self.process.returncode} while the test waited for a name that starts with "{prefix}".'
            assert time.monotonic() < deadline, f'The app shows nothing that starts with "{prefix}" after {timeout:g} seconds. It shows {self.describe()}.'
            time.sleep(DesktopUiTestCase.POLL)

    def describe(self) -> str:
        """The names of the elements of the window, so a wait that fails tells what the app showed."""
        return ", ".join(f'"{name}"' for name in self.names()) or "nothing"

    def wait_for_focus(self, name: str) -> None:
        """Waits until the element with the name takes the keyboard focus, such as the field that a screen focuses when it opens, a few frames after it shows."""
        element = self.wait_for(name)
        self.wait_until(f'The element "{name}" does not take the keyboard focus.', lambda: self.has_focus(element), 10)

    def start_typing(self, name: str) -> None:
        """Clicks the field with the name and waits until it takes the keyboard focus, which the keys that the test types then reach."""
        self.click(name)
        self.wait_for_focus(name)
