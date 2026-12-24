import dataclasses
import signal
import sys
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.platforms.apple.apple_app_check import AppleAppCheck
from tests.support.manual_clock import ManualClock
from tests.support.recorded_commands import RecordedCommands


class AppleAppCheckTest:
    """The quit check of a Mac app passes an app whose process ends with the status 0 once its window closes or the Dock quits it, and fails an app that crashes, keeps running or stops before it is asked to, and a Mac that keeps its windows from the check, while a request that it cannot serve stops it before anything builds. The app runs on a clock that the test moves, so no result depends on how fast the machine runs."""

    EXECUTABLE = Path("App.app/Contents/MacOS/App")
    # How long a real process of the tests may take to end before the test fails.
    PROCESS_SECONDS = 60

    class App:
        """The process of an app on the clock of the test: it shows its window `SHOWS_SECONDS` after it started and ends with `status` `delay` seconds after the Mac quits it, or keeps running when `status` is `None`. An app with `ends` ends by itself at that time."""

        PID = 4242
        SHOWS_SECONDS = 1.5

        def __init__(self, clock: ManualClock, status: int | None, delay: float, ends: float | None = None, output: tuple[str, ...] = ()) -> None:
            self.clock = clock
            self.status = status
            self.delay = delay
            self.ends = ends
            self.output = output
            self.started = clock.now
            self.pid = AppleAppCheckTest.App.PID
            self.stopped = False

        def shows_window(self) -> bool:
            return self.poll() is None and self.clock.now - self.started >= AppleAppCheckTest.App.SHOWS_SECONDS

        def quit(self) -> None:
            if self.status is not None:
                self.ends = self.clock.now + self.delay

        def poll(self) -> int | None:
            if self.ends is None or self.clock.now < self.ends:
                return None
            return self.status

        def wait(self, seconds: float) -> int | None:
            if self.ends is not None and self.ends <= self.clock.now + seconds:
                self.clock.now = max(self.clock.now, self.ends)
                return self.status
            self.clock.now += seconds
            return None

        def failed(self, reason: str) -> BuildError:
            return BuildError(f"{reason} The last lines of its log follow.", details="\n".join(self.output))

        def stop(self) -> None:
            self.stopped = True

    class Mac:
        """Answers the scripts of the check: the app counts one window once it shows it, and closing the window or quitting the app quits it."""

        def __init__(self, app: AppleAppCheckTest.App) -> None:
            self.app = app
            self.asked: list[str] = []

        def answer(self, command: list[str]) -> str:
            assert command[-1] == str(AppleAppCheckTest.App.PID)
            script = " ".join(command)
            if "count windows" in script:
                return "1" if self.app.shows_window() else "0"
            self.asked.append("closeButton" if "AXCloseButton" in script else "quitEvent")
            self.app.quit()
            return ""

    @staticmethod
    def check(tmp_path, app: AppleAppCheckTest.App, way: str) -> list[str]:
        """Runs the check of one way of quitting on `app` and returns the ways that the check asked for."""
        mac = AppleAppCheckTest.Mac(app)
        recorded = RecordedCommands(tmp_path, answer=mac.answer)
        AppleAppCheck(dataclasses.replace(recorded.context, clock=app.clock), lambda executable, arguments: app).check(AppleAppCheckTest.EXECUTABLE, way)
        return mac.asked

    @staticmethod
    def script(tmp_path, text: str) -> Path:
        script = tmp_path / "app"
        script.write_text(f"#!/bin/sh\n{text}\n", encoding="utf-8")
        script.chmod(0o755)
        return script

    def test_an_app_that_ends_with_the_status_0_passes_both_ways(self, tmp_path):
        assert AppleAppCheckTest.check(tmp_path, AppleAppCheckTest.App(ManualClock(), 0, 0.1), "closeButton") == ["closeButton"]
        assert AppleAppCheckTest.check(tmp_path, AppleAppCheckTest.App(ManualClock(), 0, 0.1), "quitEvent") == ["quitEvent"]

    def test_an_app_that_takes_a_while_to_end_within_the_bound_passes(self, tmp_path):
        clock = ManualClock()
        app = AppleAppCheckTest.App(clock, 0, AppleAppCheck.QUIT_SECONDS - 1)
        assert AppleAppCheckTest.check(tmp_path, app, "quitEvent") == ["quitEvent"]
        assert clock.now >= AppleAppCheckTest.App.SHOWS_SECONDS + AppleAppCheck.SETTLE_SECONDS + AppleAppCheck.QUIT_SECONDS - 1

    def test_a_crash_another_status_and_a_process_that_keeps_running_fail(self, tmp_path):
        with pytest.raises(BuildError, match="stopped by the signal 11 after quitting it as the Dock does"):
            AppleAppCheckTest.check(tmp_path, AppleAppCheckTest.App(ManualClock(), -signal.SIGSEGV, 2), "quitEvent")
        with pytest.raises(BuildError, match="ended with the status 3 after closing its window with the close button"):
            AppleAppCheckTest.check(tmp_path, AppleAppCheckTest.App(ManualClock(), 3, 2), "closeButton")

        running = AppleAppCheckTest.App(ManualClock(), None, 0)
        with pytest.raises(BuildError, match=f"kept running {AppleAppCheck.QUIT_SECONDS} seconds after closing its window with the close button"):
            AppleAppCheckTest.check(tmp_path, running, "closeButton")
        assert running.stopped

    def test_an_app_that_stops_before_it_is_quit_fails(self, tmp_path):
        app = AppleAppCheckTest.App(ManualClock(), 1, 0, ends=0.0, output=("The app could not start.",))
        with pytest.raises(BuildError, match="stopped while it started") as failed:
            AppleAppCheckTest.check(tmp_path, app, "closeButton")
        assert "The app could not start." in failed.value.details

        late = AppleAppCheckTest.App(ManualClock(), 0, 0, ends=AppleAppCheckTest.App.SHOWS_SECONDS + 1)
        with pytest.raises(BuildError, match="stopped before the check quit it"):
            AppleAppCheckTest.check(tmp_path, late, "closeButton")

    def test_an_app_without_a_window_fails_once_the_start_bound_ran_out(self, tmp_path, monkeypatch):
        monkeypatch.setattr(AppleAppCheckTest.App, "SHOWS_SECONDS", AppleAppCheck.START_SECONDS + 1)
        app = AppleAppCheckTest.App(ManualClock(), 0, 0)
        with pytest.raises(BuildError, match=f"showed no window within {AppleAppCheck.START_SECONDS} seconds"):
            AppleAppCheckTest.check(tmp_path, app, "closeButton")
        assert app.stopped

    def test_a_mac_that_keeps_the_windows_from_the_check_names_the_setting(self, tmp_path):
        app = AppleAppCheckTest.App(ManualClock(), 0, 0)
        recorded = RecordedCommands(tmp_path)
        recorded.context.process.attempt = lambda command, **options: Process.Answer(1, b"", b"")
        with pytest.raises(BuildError, match='Allow the app that runs the check, such as the terminal, in "Accessibility"'):
            AppleAppCheck(dataclasses.replace(recorded.context, clock=app.clock), lambda executable, arguments: app).check(AppleAppCheckTest.EXECUTABLE, "closeButton")

    @pytest.mark.skipif(sys.platform == "win32", reason="The app of the test is a shell script.")
    def test_the_process_of_an_app_keeps_its_last_lines_and_ends_when_it_stops(self, tmp_path):
        ended = AppleAppCheck.Run(RecordedCommands(tmp_path).context.process, AppleAppCheckTest.script(tmp_path, "echo 'The app could not start.'\nexit 1"))
        assert ended.wait(AppleAppCheckTest.PROCESS_SECONDS) == 1
        ended.reader.join(AppleAppCheckTest.PROCESS_SECONDS)
        assert not ended.reader.is_alive()
        assert ended.failed("The app stopped while it started.").details == "The app could not start."

        running = AppleAppCheck.Run(RecordedCommands(tmp_path).context.process, AppleAppCheckTest.script(tmp_path, "exec sleep 600"))
        assert running.poll() is None
        running.stop()
        assert running.poll() == -signal.SIGKILL

    @staticmethod
    def unbuilt(architectures: tuple[str, ...] | None) -> None:
        pytest.fail("The check built the app before it checked the request.")

    def test_a_request_that_the_check_cannot_serve_stops_it_before_anything_builds(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        check = AppleAppCheck(RecordedCommands(tmp_path).context, lambda executable, arguments: pytest.fail("The check started the app."))
        for target, device, api, problem in (
            ("ios-simulator", None, None, 'takes "--target macos" or "catalyst", not "ios-simulator"'),
            ("macos", "MAC", None, 'takes no "--device"'),
            ("catalyst", None, "metal", 'takes no "--graphics-api"'),
        ):
            product = ProductRequest(tmp_path, target, Configuration.DEBUG, Configuration.RELEASE, None)
            with pytest.raises(UnsupportedTargetError, match=problem):
                check.run(StartCheckRequest(product, device, api), AppleAppCheckTest.unbuilt)
