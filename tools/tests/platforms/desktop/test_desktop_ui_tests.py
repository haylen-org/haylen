from pathlib import Path

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.ui_test_request import UiTestRequest
from haylen.platforms.desktop.desktop_ui_tests import DesktopUiTests
from tests.support.recorded_commands import RecordedCommands


class DesktopUiTestsTest:
    """The Windows runner runs pytest on the Python tests of the app with the settings of the runner, the classes that the run names alone, and the UI tests of desktops take only the target of Windows."""

    def test_the_windows_run_runs_pytest_on_the_tests_of_the_app_with_the_settings_of_the_runner(self):
        command = DesktopUiTests.command(Path("/app/ui-tests/windows"), ["TextInputTests", "MenuTests"])
        assert command[1:4] == ["-m", "pytest", str(Path("/app/ui-tests/windows"))]
        assert command[command.index("-c") + 1] == str(DesktopUiTests.SUPPORT / "pytest.ini")
        assert command[-2:] == ["-k", "TextInputTests or MenuTests"]
        assert "-k" not in DesktopUiTests.command(Path("/app/ui-tests/windows"))
        environment = DesktopUiTests.environment({"PATH": "/bin"}, Path("/products/tests.exe"), Path("/screenshots"))
        assert environment == {"PATH": "/bin", "HAYLEN_UI_APP": str(Path("/products/tests.exe")), "HAYLEN_UI_OUTPUT": str(Path("/screenshots")), "PYTHONPATH": str(DesktopUiTests.SUPPORT)}
        assert (DesktopUiTests.SUPPORT / "haylen_ui_test_case.py").is_file()
        assert DesktopUiTests.STARTED.search("collected 5 items")

    def test_the_ui_tests_of_desktops_take_only_the_target_of_windows(self, tmp_path):
        product = ProductRequest(tmp_path, "linux", Configuration.DEBUG, Configuration.RELEASE, None)
        tests = DesktopUiTests(RecordedCommands(tmp_path).context)
        with pytest.raises(UnsupportedTargetError, match='so they take "--target windows", not "linux"'):
            tests.run(UiTestRequest(product, None, (), ()), lambda architectures: pytest.fail("The run built the app before it checked its target."))
