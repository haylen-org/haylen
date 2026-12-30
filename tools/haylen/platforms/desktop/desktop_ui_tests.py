import os
import re
import sys
from collections.abc import Callable, Mapping, Sequence
from pathlib import Path

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.ui_test_request import UiTestRequest
from haylen.pipeline.device_farm_ui_tests import DeviceFarmUiTests
from haylen.pipeline.ui_test_folder import UiTestFolder
from haylen.pipeline.ui_test_run import UiTestRun
from haylen.toolchains.path_tool import PathTool


class DesktopUiTests:
    """Runs the UI tests of an app on this Windows or Linux machine: the app builds for the processor of this machine through the build that the pipeline hands the backend, and pytest runs the Python tests of the folder `ui-tests/windows` or `ui-tests/linux` of the app, which derive from the `HaylenUiTestCase` of the system in `engine/tests/devices`. On Windows they drive the app through UI Automation, which reads the accessibility tree that the engine gives the screen readers of Windows, and through the mouse and the keys of `SendInput`, which reach the window in front of the desktop of the person who is signed in, so the machine runs nothing else meanwhile. On Linux they drive it through AT-SPI, the tree of the screen readers of Linux, and through the mouse and the keys of the extension XTEST, on the X server without a screen of Xvfb and a session bus that live for the run alone, so nothing of them reaches the desktop of the person. The run fails on a failed test and keeps the screenshots of the tests."""

    SUPPORT = Repository.ENGINE / "tests" / "devices"
    # The folder of what the tests of both systems share, next to the folder of each system, which has the name of its target.
    SHARED = SUPPORT / "desktop"
    LANGUAGE = "Python"
    PATTERN = "test_*.py"
    # The line of pytest that starts the tests, which the bound of the start of the run waits for.
    STARTED = re.compile(r"^collecting \.\.\. collected \d+ items?")
    # The screen that Xvfb gives the tests of Linux, large enough for the window of an app at its design size, with the 24 bits of color that the GPU drivers present.
    SCREEN = "-screen 0 1920x1080x24"
    LINUX_PACKAGES = 'The UI tests of Linux run on a display and a session bus of their own. Install Xvfb, D-Bus, AT-SPI and the XTEST library, such as with "sudo apt install xvfb xauth dbus at-spi2-core libxtst6".'

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def command(target: str, tests: Path, classes: Sequence[str] = ()) -> list[str]:
        """The command of pytest that runs the test classes of the folder with the settings of the runner, the classes that `classes` names alone or every class, with each test on a line of its own."""
        command = [sys.executable, "-m", "pytest", str(tests), "-c", str(DesktopUiTests.SHARED / "pytest.ini"), "--rootdir", str(tests), "-v"]
        if classes:
            command += ["-k", " or ".join(classes)]
        return [*DesktopUiTests.session(), *command] if target == "linux" else command

    @staticmethod
    def session() -> list[str]:
        """The start of the command of Linux, which gives the tests an X server without a screen and, inside it, so the services of the bus find that server, a session bus, both of which end with the tests."""
        display = PathTool("xvfb-run", DesktopUiTests.LINUX_PACKAGES).require()
        bus = PathTool("dbus-run-session", DesktopUiTests.LINUX_PACKAGES).require()
        return [str(display), "--auto-servernum", f"--server-args={DesktopUiTests.SCREEN}", str(bus), "--"]

    @staticmethod
    def environment(target: str, base: dict[str, str], executable: Path, output: Path) -> dict[str, str]:
        """The environment of the tests, which names the executable of the app, the folder of the screenshots and the folders of `HaylenUiTestCase`, which the tests import."""
        folders = os.pathsep.join(str(folder) for folder in (DesktopUiTests.SUPPORT / target, DesktopUiTests.SHARED))
        return {**base, "HAYLEN_UI_APP": str(executable), "HAYLEN_UI_OUTPUT": str(output), "PYTHONPATH": folders}

    def run(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        target = request.product.target
        if Host.system() != target:
            raise UnsupportedTargetError(f'The UI tests of "{target}" drive an app on a "{target}" machine, and this machine runs "{Host.system()}".')
        if request.device is not None:
            raise UnsupportedTargetError(f'The UI tests of "{target}" run on this machine, so they take no "--device".')
        if request.device_farm:
            DeviceFarmUiTests.require(target)
        folder = request.product.app_folder
        tests = UiTestFolder.tests(folder, target, DesktopUiTests.LANGUAGE, DesktopUiTests.PATTERN)
        command = DesktopUiTests.command(target, tests, request.classes)

        product = build(None)
        output = UiTestFolder.output(folder, target)
        self.context.terminal.step(f'Running the UI tests of "{product.prepared.product.app.name}" on this machine')
        environment = DesktopUiTests.environment(target, dict(self.context.environment), product.components[0].path, output)
        UiTestRun(self.context, DesktopUiTests.STARTED, session=target == "linux").run(command, environment)
        if any(output.iterdir()):
            self.context.terminal.info(f"The screenshots of the UI tests are in `{Repository.shown(output)}`.")
        self.context.terminal.success("The UI tests passed on this machine.")
        return {"app": str(folder), "target": target, "device": "this machine", "screenshots": str(output)}
