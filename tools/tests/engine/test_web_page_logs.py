from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.web_checks import WebChecks


class WebPageLogsTest:
    """A page whose check fails keeps its whole log in a file that the error names, while the error shows its last lines and those of the output of its browser."""

    BROWSER = "[0101/000000.000000:ERROR:gpu_process_host.cc] The GPU process exited."

    def test_a_failed_page_keeps_its_whole_log_in_a_file(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(WebChecks, "PAGE_LOGS", tmp_path / "web-checks")
        lines = [f"Line {index} of the page." for index in range(WebChecks.SHOWN_LOG_LINES * 3)]
        report = {"steps": [{"name": "ready", "reached": True}], "failure": 'The step "ran" did not hold.', "stalled": None, "log": lines, "browser": WebPageLogsTest.BROWSER}

        with pytest.raises(BuildError) as failure:
            WebChecks.check_steps(report, ["ready", "ran"], "The page of the editor check in the Worker mode")

        kept = tmp_path / "web-checks" / "the-page-of-the-editor-check-in-the-worker-mode.log"
        assert kept.read_text(encoding="utf-8") == "\n".join(lines) + "\n"
        assert str(kept) in str(failure.value)
        assert failure.value.details == "\n".join(lines[-WebChecks.SHOWN_LOG_LINES :]) + f"\n\nThe output of the browser:\n{WebPageLogsTest.BROWSER}"

    def test_a_page_whose_browser_stopped_answering_fails_with_the_command_and_the_last_step(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        # The canvas check once waited six hours for a browser that never answered, so a command without an answer ends the check with what it reached.
        monkeypatch.setattr(WebChecks, "PAGE_LOGS", tmp_path / "web-checks")
        stalled = 'The browser did not answer the command "Runtime.evaluate" of its debugging protocol within 30 seconds.'
        report = {"steps": [{"name": "ready", "reached": True}], "failure": None, "stalled": stalled, "log": ["The canvas check is ready."], "browser": WebPageLogsTest.BROWSER}

        with pytest.raises(BuildError) as failure:
            WebChecks.check_steps(report, ["ready", "fills the page"], "The page of the canvas check")

        assert failure.value.message.startswith(f'The page of the canvas check stopped answering: {stalled} It reached the step "ready".')
        assert WebPageLogsTest.BROWSER in failure.value.details

    def test_a_page_that_passed_keeps_no_log(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(WebChecks, "PAGE_LOGS", tmp_path / "web-checks")
        report = {"steps": [{"name": "ready", "reached": True}], "failure": None, "stalled": None, "log": ["A line."], "browser": ""}

        WebChecks.check_steps(report, ["ready"], "The page of the fullscreen check")

        assert not (tmp_path / "web-checks").exists()
