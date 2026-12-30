import os
import sys
from pathlib import Path

import pytest

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.ui_test_request import UiTestRequest
from haylen.platforms.desktop.desktop_ui_tests import DesktopUiTests
from haylen.toolchains.path_tool import PathTool
from tests.support.recorded_commands import RecordedCommands


class DesktopUiTestsTest:
    """The runner of the desktops runs pytest on the Python tests of the app for the system of the target, on Linux on a display and a session bus that end with the tests, with the classes that the run names alone, and only on a machine of that system."""

    @staticmethod
    def request(app: Path, target: str, device: str | None = None) -> UiTestRequest:
        return UiTestRequest(ProductRequest(app, target, Configuration.DEBUG, Configuration.RELEASE, None), device, (), ())

    @staticmethod
    def unbuilt(architectures: tuple[str, ...] | None) -> None:
        pytest.fail("The run built the app before it checked the request.")

    def test_the_run_of_windows_runs_pytest_on_the_tests_of_the_app_with_the_settings_of_the_runner(self):
        tests = Path("/app/ui-tests/windows")
        command = DesktopUiTests.command("windows", tests, ["TextInputTests", "MenuTests"])
        assert command[:4] == [sys.executable, "-m", "pytest", str(tests)]
        assert Path(command[command.index("-c") + 1]).is_file()
        assert command[-2:] == ["-k", "TextInputTests or MenuTests"]
        assert "-k" not in DesktopUiTests.command("windows", tests)
        assert DesktopUiTests.STARTED.search("collecting ... collected 5 items")

    def test_the_run_of_linux_starts_pytest_inside_a_display_and_a_session_bus_of_its_own(self, monkeypatch):
        monkeypatch.setattr(PathTool, "find", lambda self: Path("/usr/bin") / self.name)
        command = DesktopUiTests.command("linux", Path("/app/ui-tests/linux"))
        tests = command.index(sys.executable)
        assert command[0] == str(Path("/usr/bin/xvfb-run"))
        assert command[tests - 2 : tests] == [str(Path("/usr/bin/dbus-run-session")), "--"]

        monkeypatch.setattr(PathTool, "find", lambda self: None)
        with pytest.raises(MissingToolchainError, match=r'"xvfb-run" was not found.*sudo apt install xvfb'):
            DesktopUiTests.command("linux", Path("/app/ui-tests/linux"))

    @pytest.mark.parametrize("target", ["windows", "linux"])
    def test_the_tests_find_the_app_the_folder_of_the_screenshots_and_the_test_case_of_their_system(self, target):
        environment = DesktopUiTests.environment(target, {"PATH": "/bin"}, Path("/products/tests"), Path("/screenshots"))
        folders = [Path(folder) for folder in environment.pop("PYTHONPATH").split(os.pathsep)]
        assert environment == {"PATH": "/bin", "HAYLEN_UI_APP": str(Path("/products/tests")), "HAYLEN_UI_OUTPUT": str(Path("/screenshots"))}
        for module in ("haylen_ui_test_case.py", "desktop_ui_test_case.py"):
            assert any((folder / module).is_file() for folder in folders)

    def test_a_machine_of_another_system_and_a_device_are_refused_before_anything_builds(self, tmp_path, monkeypatch):
        tests = DesktopUiTests(RecordedCommands(tmp_path).context)
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        with pytest.raises(UnsupportedTargetError, match='drive an app on a "linux" machine, and this machine runs "macos"'):
            tests.run(DesktopUiTestsTest.request(tmp_path, "linux"), DesktopUiTestsTest.unbuilt)
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        with pytest.raises(UnsupportedTargetError, match='so they take no "--device"'):
            tests.run(DesktopUiTestsTest.request(tmp_path, "linux", "PHONE"), DesktopUiTestsTest.unbuilt)
