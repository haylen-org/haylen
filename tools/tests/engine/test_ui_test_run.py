import os
import re
import sys
import time

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.engine.ui_test_run import UiTestRun
from haylen.engine.ui_tests import UiTests
from tests.support.tooling_fixture import ToolingFixture


class UiTestRunTest:
    @staticmethod
    def fail_on_ask(line: str) -> None:
        """Answers the line "ask" with a failure and every other line with nothing."""
        if line == "ask":
            raise BuildError("The answer failed.")

    def test_a_runner_that_starts_no_suite_stops_with_a_sentence(self, tmp_path):
        terminal = ToolingFixture(tmp_path).context.terminal
        command = [sys.executable, "-c", "import time; time.sleep(30)"]
        with pytest.raises(BuildError, match=re.escape("The UI test runner started no test within 1 seconds")):
            UiTestRun(terminal).run(command, os.environ, start_seconds=1)

    def test_a_runner_that_starts_runs_to_its_end(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        command = [sys.executable, "-c", "import time; print(\"Test Suite 'All tests' started at now\", flush=True); time.sleep(2)"]
        UiTestRun(fixture.context.terminal).run(command, os.environ, start_seconds=1)
        assert "Test Suite 'All tests' started" in fixture.output.getvalue()

    def test_a_runner_that_a_requirement_of_the_platform_stopped_names_the_requirement(self, tmp_path):
        terminal = ToolingFixture(tmp_path).context.terminal
        failure = "Failed to initialize for UI testing: Timed out while enabling automation mode."
        command = [sys.executable, "-c", f"import sys; print({failure!r}); sys.exit(65)"]
        with pytest.raises(BuildError, match=re.escape('Turn on "Enable UI Automation" in Settings > Developer on the device')):
            UiTestRun(terminal).run(command, os.environ, start_seconds=30)

    def test_a_run_answers_each_line_and_ends_the_runner_when_an_answer_fails(self, tmp_path):
        terminal = ToolingFixture(tmp_path).context.terminal
        heard: list[str] = []
        command = [sys.executable, "-c", "print(\"Test Suite 'All tests' started\", flush=True); print('first', flush=True)"]
        UiTestRun(terminal, answer=heard.append).run(command, os.environ, start_seconds=30)
        assert heard == ["Test Suite 'All tests' started", "first"]

        command = [sys.executable, "-c", "import time; print('ask', flush=True); time.sleep(30)"]
        started = time.monotonic()
        with pytest.raises(BuildError, match=re.escape("The answer failed.")):
            UiTestRun(terminal, answer=UiTestRunTest.fail_on_ask).run(command, os.environ, start_seconds=30)
        assert time.monotonic() - started < 20

    def test_a_runner_that_prints_nothing_for_too_long_stops_with_the_test_it_ran(self, tmp_path):
        terminal = ToolingFixture(tmp_path).context.terminal
        lines = ["Test Suite 'All tests' started", "Test Case '-[HaylenUITests.LongListTests testAFingerScrolls]' started."]
        command = [sys.executable, "-c", f"import time; print({chr(10).join(lines)!r}, flush=True); time.sleep(30)"]
        started = time.monotonic()
        with pytest.raises(BuildError, match=re.escape('printed nothing for 1 seconds while it ran the test "LongListTests.testAFingerScrolls"')):
            UiTestRun(terminal).run(command, os.environ, start_seconds=30, quiet_seconds=1)
        assert time.monotonic() - started < 20

        lines.append("Test Case '-[HaylenUITests.LongListTests testAFingerScrolls]' failed (12.345 seconds).")
        command = [sys.executable, "-c", f"import time; print({chr(10).join(lines)!r}, flush=True); time.sleep(30)"]
        with pytest.raises(BuildError, match=re.escape('printed nothing for 1 seconds after the test "LongListTests.testAFingerScrolls" ended')):
            UiTestRun(terminal).run(command, os.environ, start_seconds=30, quiet_seconds=1)

    def test_the_bound_of_silence_outlasts_the_longest_test_that_xcodebuild_lets_run(self):
        assert UiTestRun.QUIET_SECONDS > UiTests.TEST_SECONDS

    def test_every_scheme_runs_its_tests_without_a_debugger(self):
        spec = (Repository.ENGINE / "tests" / "ui" / "apple" / "project.yml").read_text(encoding="utf-8")
        schemes = spec.split("\nschemes:\n")[1]
        assert re.findall(r"^  (\w+):$", schemes, re.MULTILINE) == ["iOS", "tvOS", "visionOS", "macOS"]
        assert schemes.count("debugEnabled: false") == 4
        assert "testTargets" not in spec
