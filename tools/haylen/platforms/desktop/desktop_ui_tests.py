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


class DesktopUiTests:
    """Runs the UI tests of an app on this Windows machine: the app builds for the processor of this machine through the build that the pipeline hands the backend, and pytest runs the Python tests of the folder `ui-tests/windows` of the app, which derive from `HaylenUiTestCase` of `engine/tests/ui/windows`. They drive the app through UI Automation, which reads the accessibility tree that the engine gives the screen readers of Windows, and through the mouse and the keys of `SendInput`, which reach the window in front of the desktop of the person who is signed in, so the machine runs nothing else meanwhile. The run fails on a failed test and keeps the screenshots of the tests."""

    SUPPORT = Repository.ENGINE / "tests" / "ui" / "windows"
    # The folder of the tests of the runner inside the folder of the UI tests of an app, with their language and their files.
    RUNNER = "windows"
    LANGUAGE = "Python"
    PATTERN = "test_*.py"
    # The line of pytest that starts the tests, which the bound of the start of the run waits for.
    STARTED = re.compile(r"^collected \d+ items?")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def command(tests: Path, classes: Sequence[str] = ()) -> list[str]:
        """The command of pytest that runs the test classes of the folder with the settings of the runner, the classes that `classes` names alone or every class, with each test on a line of its own."""
        command = [sys.executable, "-m", "pytest", str(tests), "-c", str(DesktopUiTests.SUPPORT / "pytest.ini"), "--rootdir", str(tests), "-v"]
        if classes:
            command += ["-k", " or ".join(classes)]
        return command

    @staticmethod
    def environment(base: dict[str, str], executable: Path, output: Path) -> dict[str, str]:
        """The environment of the tests, which names the executable of the app, the folder of the screenshots and the folder of `HaylenUiTestCase`, which the tests import."""
        return {**base, "HAYLEN_UI_APP": str(executable), "HAYLEN_UI_OUTPUT": str(output), "PYTHONPATH": str(DesktopUiTests.SUPPORT)}

    def run(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        target = request.product.target
        if target != DesktopUiTests.RUNNER:
            raise UnsupportedTargetError(f'The UI tests of desktops drive the desktop of a Windows machine, so they take "--target windows", not "{target}".')
        if Host.system() != "windows":
            raise UnsupportedTargetError(f'The UI tests of Windows drive the desktop of a Windows machine, and this machine runs "{Host.system()}".')
        if request.device is not None:
            raise UnsupportedTargetError('The UI tests of "windows" run on this machine, so they take no "--device".')
        if request.device_farm:
            DeviceFarmUiTests.require(target)
        folder = request.product.app_folder
        tests = UiTestFolder.tests(folder, DesktopUiTests.RUNNER, DesktopUiTests.LANGUAGE, DesktopUiTests.PATTERN)

        product = build((Host.architecture(),))
        output = UiTestFolder.output(folder, DesktopUiTests.RUNNER)
        self.context.terminal.step(f'Running the UI tests of "{product.prepared.product.app.name}" on this machine')
        executable = product.components[0].path
        UiTestRun(self.context, DesktopUiTests.STARTED).run(DesktopUiTests.command(tests, request.classes), DesktopUiTests.environment(dict(self.context.environment), executable, output))
        if any(output.iterdir()):
            self.context.terminal.info(f"The screenshots of the UI tests are in `{Repository.shown(output)}`.")
        self.context.terminal.success("The UI tests passed on this machine.")
        return {"app": str(folder), "target": target, "device": "this machine", "screenshots": str(output)}
