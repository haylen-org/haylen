import json
from pathlib import Path
from types import SimpleNamespace

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.served_site import ServedSite
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.platforms.web.web_app_check import WebAppCheck
from haylen.toolchains.emscripten import Emscripten
from tests.support.recorded_commands import RecordedCommands


class WebAppCheckTest:
    """The start check of an app on the web opens the page of the app on each graphics API in a browser of its own, checks the start and the loading of each page and stops the server and the browser in every case."""

    @staticmethod
    def report(**changes: object) -> dict:
        """The report of the driver for an app of development that started on WebGPU after a splash without a logo that loaded in order, with the fields that `changes` replaces."""
        splash = [
            {"percent": percent, "starting": starting, "ended": ended, "logo": None, "images": 0, "bar": True}
            for percent, starting, ended in (("0%", True, False), ("100%", False, False), ("100%", False, True))
        ]
        resources = [{"url": f"http://127.0.0.1:8000/{path}", "start": 1.0, "end": 2.0} for path in ("haylen.wasm", "app.zip")]
        started = {
            "drawsThrough": "webGpu",
            "firstFrame": True,
            "splashFailure": None,
            "stopped": None,
            "exceptions": [],
            "log": [{"level": "info", "text": '[2026-11-16 10:00:00.000] [info] The app draws through "webGpu".'}],
            "splash": splash,
            "resources": resources,
            "expired": False,
            "stalled": False,
        }
        return {**started, **changes}

    @staticmethod
    def request(tmp_path: Path, configuration: Configuration, device: str | None, api: str | None) -> StartCheckRequest:
        return StartCheckRequest(ProductRequest(tmp_path, "web", configuration, Configuration.RELEASE, None), device, api)

    @staticmethod
    def unbuilt(architectures: tuple[str, ...] | None) -> None:
        pytest.fail("The check built the app before it checked the request.")

    def test_only_the_apis_of_the_web_and_no_device_are_checked_before_anything_builds(self, tmp_path):
        check = WebAppCheck(RecordedCommands(tmp_path).context)
        with pytest.raises(UnsupportedTargetError, match='not "metal"'):
            check.run(WebAppCheckTest.request(tmp_path, Configuration.DEBUG, None, "metal"), WebAppCheckTest.unbuilt)
        with pytest.raises(UnsupportedTargetError, match='so it takes no "--device"'):
            check.run(WebAppCheckTest.request(tmp_path, Configuration.DEBUG, "PHONE", None), WebAppCheckTest.unbuilt)

    def test_each_api_opens_in_a_browser_of_its_own_and_a_failed_start_still_stops_the_server_and_the_browser(self, tmp_path, monkeypatch):
        ended = []
        monkeypatch.setattr(ServedSite, "__init__", lambda self, folder: None)
        monkeypatch.setattr(ServedSite, "__enter__", lambda self: self)
        monkeypatch.setattr(ServedSite, "__exit__", lambda self, *_: ended.append("server"))
        monkeypatch.setattr(ServedSite, "page", lambda self, query="", path="": f"http://127.0.0.1:8000/{query}")
        monkeypatch.setattr(HeadlessBrowser, "__enter__", lambda self: 9222)
        monkeypatch.setattr(HeadlessBrowser, "__exit__", lambda self, *_: ended.append(("browser", tuple(self.arguments))))
        monkeypatch.setattr(Emscripten, "node", staticmethod(lambda: Path("node")))
        site = tmp_path / "site"
        site.mkdir()
        (site / "config.json").write_text(json.dumps({"splash": {"logo": "splash.svg"}}), encoding="utf-8")
        product = SimpleNamespace(path=site, prepared=SimpleNamespace(product=SimpleNamespace(app=SimpleNamespace(name="Tests"))))

        reports = {"webGpu": WebAppCheckTest.report(), "webGl2": WebAppCheckTest.report(drawsThrough="webGl2", firstFrame=False, expired=True)}
        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps(reports[command[3].rsplit("=", 1)[1]]))
        with pytest.raises(BuildError, match='The page of "Tests" on "webGl2" did not draw the first complete frame'):
            WebAppCheck(recorded.context).run(WebAppCheckTest.request(tmp_path, Configuration.RELEASE, None, None), lambda architectures: product)

        pages = [command[3] for command in recorded.commands]
        assert pages == ["http://127.0.0.1:8000/?graphicsApi=webGpu", "http://127.0.0.1:8000/?graphicsApi=webGl2"]
        assert ended == [("browser", HeadlessBrowser.software_gpu()), ("browser", HeadlessBrowser.software_gpu()), "server"]

    def test_hands_the_page_the_launch_arguments_and_follows_an_app_that_quits_by_itself(self, tmp_path, monkeypatch):
        monkeypatch.setattr(ServedSite, "__init__", lambda self, folder: None)
        monkeypatch.setattr(ServedSite, "__enter__", lambda self: self)
        monkeypatch.setattr(ServedSite, "__exit__", lambda self, *_: None)
        monkeypatch.setattr(ServedSite, "page", lambda self, query="", path="": f"http://127.0.0.1:8000/{query}")
        monkeypatch.setattr(HeadlessBrowser, "__enter__", lambda self: 9222)
        monkeypatch.setattr(HeadlessBrowser, "__exit__", lambda self, *_: None)
        monkeypatch.setattr(Emscripten, "node", staticmethod(lambda: Path("node")))
        site = tmp_path / "site"
        site.mkdir()
        (site / "config.json").write_text(json.dumps({"splash": {"logo": "splash.svg"}}), encoding="utf-8")
        product = SimpleNamespace(path=site, prepared=SimpleNamespace(product=SimpleNamespace(app=SimpleNamespace(name="Tests"))))
        request = StartCheckRequest(ProductRequest(tmp_path, "web", Configuration.DEBUG, Configuration.RELEASE, None), None, "webGpu", ("--run-all", "--test", "PLG 030"), until_quit=True)

        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps(WebAppCheckTest.report(stopped={"status": 0})))
        result = WebAppCheck(recorded.context).run(request, lambda architectures: product)

        assert recorded.commands[0][3:] == ["http://127.0.0.1:8000/?graphicsApi=webGpu&argument=--run-all&argument=--test&argument=PLG%20030", "180", "untilQuit"]
        assert result["log"] == {"webGpu": ['[2026-11-16 10:00:00.000] [info] The app draws through "webGpu".']}
