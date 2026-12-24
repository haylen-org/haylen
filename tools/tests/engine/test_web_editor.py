import functools
import json
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.web_checks import WebChecks
from haylen.toolchains.emscripten import Emscripten
from tests.support.recorded_commands import RecordedCommands


class WebEditorTest:
    """A check of the web fails its command when one of the pages that it opens failed, so a red check never passes as green."""

    @staticmethod
    def report(failing: str, command: list[str]) -> str:
        """What the driver of a page reports: every step of its mode reached, with a failure on the page of the mode that fails."""
        mode, steps = ("worker", WebChecks.WORKER_STEPS) if command[-1] == "worker" else ("page", WebChecks.EDITOR_STEPS)
        failure = "The app stopped." if mode == failing else None
        return json.dumps({"steps": [{"name": step, "reached": True} for step in steps], "failure": failure, "stalled": None, "log": []})

    @pytest.mark.parametrize("failing", ["page", "worker"])
    def test_a_page_that_failed_fails_the_editor_check(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, failing: str):
        player = tmp_path / "player"
        player.mkdir()
        monkeypatch.setattr(WebChecks, "web_player", lambda self: player)
        monkeypatch.setattr(WebChecks, "PAGE_LOGS", tmp_path / "web-checks")
        monkeypatch.setattr(Emscripten, "node", staticmethod(lambda: Path("node")))
        monkeypatch.setattr(HeadlessBrowser, "__enter__", lambda browser: 9222)
        monkeypatch.setattr(HeadlessBrowser, "__exit__", lambda browser, *_: None)

        recorded = RecordedCommands(tmp_path, answer=functools.partial(WebEditorTest.report, failing))
        with pytest.raises(BuildError, match=r"reported an error: The app stopped\."):
            WebChecks(recorded.context, None).editor(None)
