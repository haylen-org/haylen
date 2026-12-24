import dataclasses

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.platforms.android.android_app_check import AndroidAppCheck
from haylen.platforms.android.android_launcher import AndroidLauncher
from tests.support.manual_clock import ManualClock
from tests.support.recorded_commands import RecordedCommands


class AndroidAppCheckTest:
    """The start check of an app on Android passes an app that drew through its graphics API and kept running without an error, names the first reason of a start that went wrong with the end of the log, and takes no graphics API, since an Android app picks its own."""

    STARTS = f"I/haylen: Haylen {Repository.engine_version()} starts the app."
    DRAWS = 'I/haylen  : [2026-11-19 02:24:19.878] [info] The app draws through "vulkan".'

    class Dumps:
        """The dumps of the log of a device, one after the other, which keeps the last one."""

        def __init__(self, logs: list[list[str]]) -> None:
            self.logs = logs
            self.read = 0

        def answer(self, command: list[str]) -> str:
            index = min(self.read, len(self.logs) - 1)
            self.read += 1
            return "\n".join(self.logs[index])

    @staticmethod
    def follow(tmp_path, monkeypatch, logs: list[list[str]], alive: bool = True) -> str:
        """Follows the start of an app whose log reads `logs` one dump after the other, keeping the last one, while its process runs or not."""
        (tmp_path / "android-sdk").mkdir(parents=True)
        clock = ManualClock()
        monkeypatch.setattr(AndroidLauncher, "pid", lambda self, serial, package: "4242" if alive else "")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "android-sdk")}, AndroidAppCheckTest.Dumps(logs).answer)
        return AndroidAppCheck(dataclasses.replace(recorded.context, clock=clock)).follow("emulator-5554", "com.haylen.app.tests")

    @staticmethod
    def crash(process: str, exception: str) -> list[str]:
        """The lines that Android logs for a crash of Java in a process."""
        return ["E/AndroidRuntime: FATAL EXCEPTION: main", f"E/AndroidRuntime: Process: {process}, PID: 4242", f"E/AndroidRuntime: {exception}"]

    def test_an_app_that_draws_and_keeps_running_passes_with_its_graphics_api(self, tmp_path, monkeypatch):
        logs = [[AndroidAppCheckTest.STARTS], [AndroidAppCheckTest.STARTS, AndroidAppCheckTest.DRAWS]]
        assert AndroidAppCheckTest.follow(tmp_path, monkeypatch, logs) == "vulkan"

    def test_a_crash_of_another_app_of_the_device_leaves_the_start_alone(self, tmp_path, monkeypatch):
        other = AndroidAppCheckTest.crash("com.example.weather", "java.lang.NullPointerException")
        assert AndroidAppCheckTest.follow(tmp_path, monkeypatch, [[AndroidAppCheckTest.STARTS, *other, AndroidAppCheckTest.DRAWS]]) == "vulkan"

    def test_a_crash_of_java_an_error_of_the_engine_and_an_ended_process_fail_the_start(self, tmp_path, monkeypatch):
        crash = AndroidAppCheckTest.crash("com.haylen.app.tests", "java.lang.UnsatisfiedLinkError: No implementation found for void dev.haylen.HaylenActivity.nativeTelevision(boolean)")
        with pytest.raises(BuildError, match=r"logged an error while it started: java\.lang\.UnsatisfiedLinkError") as failed:
            AndroidAppCheckTest.follow(tmp_path / "crash", monkeypatch, [crash])
        assert "nativeTelevision" in failed.value.details

        with pytest.raises(BuildError, match=r"logged an error while it started: \[error\] The app stopped with an error"):
            AndroidAppCheckTest.follow(tmp_path / "error", monkeypatch, [[AndroidAppCheckTest.DRAWS, "E/haylen  : [error] The app stopped with an error."]])
        with pytest.raises(BuildError, match="stopped while it started"):
            AndroidAppCheckTest.follow(tmp_path / "ended", monkeypatch, [[AndroidAppCheckTest.DRAWS]], alive=False)
        with pytest.raises(BuildError, match="did not log the graphics API it draws through within 180 seconds"):
            AndroidAppCheckTest.follow(tmp_path / "silent", monkeypatch, [[AndroidAppCheckTest.STARTS]])

    def test_an_android_app_picks_its_graphics_api_so_the_check_takes_none(self, tmp_path):
        product = ProductRequest(tmp_path, "android", Configuration.DEBUG, Configuration.RELEASE, None)
        check = AndroidAppCheck(RecordedCommands(tmp_path).context)
        with pytest.raises(UnsupportedTargetError, match='takes no "--graphics-api"'):
            check.run(StartCheckRequest(product, None, "vulkan"), lambda architectures: pytest.fail("The check built the app before it checked the request."))
