from pathlib import Path
from types import SimpleNamespace

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.served_site import ServedSite
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.ui_test_request import UiTestRequest
from haylen.pipeline.ui_test_folder import UiTestFolder
from haylen.pipeline.ui_test_run import UiTestRun
from haylen.platforms.web.web_ui_tests import WebUiTests
from haylen.toolchains.emscripten import Emscripten
from tests.support.recorded_commands import RecordedCommands


class WebUiTestsTest:
    """The UI tests of an app on the web run in a headless browser that opens the served site of the app, which the run stops with the browser whatever the tests answer."""

    @staticmethod
    def request(app: Path, device: str | None = None, classes: tuple[str, ...] = (), device_farm: tuple[str, ...] = ()) -> UiTestRequest:
        return UiTestRequest(ProductRequest(app, "web", Configuration.DEBUG, Configuration.RELEASE, None), device, device_farm, classes)

    @staticmethod
    def failed(run: UiTestRun, command: list[str], environment: dict[str, str]) -> None:
        raise BuildError(" ".join(command))

    @staticmethod
    def unbuilt(architectures: tuple[str, ...] | None) -> None:
        pytest.fail("The run built the app before it checked the request.")

    def test_a_device_a_phone_of_device_farm_and_an_app_without_tests_are_refused_before_anything_builds(self, tmp_path):
        tests = WebUiTests(RecordedCommands(tmp_path).context)
        with pytest.raises(UnsupportedTargetError, match='so they take no "--device"'):
            tests.run(WebUiTestsTest.request(tmp_path, device="PHONE"), WebUiTestsTest.unbuilt)
        with pytest.raises(UnsupportedTargetError, match="Device Farm runs"):
            tests.run(WebUiTestsTest.request(tmp_path, device_farm=("Google Pixel 9",)), WebUiTestsTest.unbuilt)
        with pytest.raises(InvalidManifestError, match=r'no UI tests for "web"\. Write them in JavaScript'):
            tests.run(WebUiTestsTest.request(tmp_path), WebUiTestsTest.unbuilt)

    def test_the_runner_takes_the_browser_the_page_and_the_classes_and_a_failed_test_still_stops_the_server_and_the_browser(self, tmp_path, monkeypatch):
        ended = []
        flags = []
        monkeypatch.setattr(ServedSite, "__init__", lambda self, folder: None)
        monkeypatch.setattr(ServedSite, "__enter__", lambda self: self)
        monkeypatch.setattr(ServedSite, "__exit__", lambda self, *_: ended.append("server"))
        monkeypatch.setattr(ServedSite, "page", lambda self, query="", path="": f"http://127.0.0.1:8000/{query}")
        monkeypatch.setattr(HeadlessBrowser, "__enter__", lambda self: flags.extend(self.arguments) or 9222)
        monkeypatch.setattr(HeadlessBrowser, "__exit__", lambda self, *_: ended.append("browser"))
        monkeypatch.setattr(Emscripten, "node", staticmethod(lambda: Path("node")))
        output = tmp_path / "output"
        output.mkdir()
        monkeypatch.setattr(UiTestFolder, "output", staticmethod(lambda folder, name: output))
        monkeypatch.setattr(UiTestRun, "run", WebUiTestsTest.failed)
        tests = tmp_path / "ui-tests" / "web"
        tests.mkdir(parents=True)
        (tests / "menu-tests.mjs").write_text("export default class MenuTests {}\n", encoding="utf-8")
        product = SimpleNamespace(path=tmp_path / "site", prepared=SimpleNamespace(product=SimpleNamespace(app=SimpleNamespace(name="Tests"))))

        with pytest.raises(BuildError) as failure:
            WebUiTests(RecordedCommands(tmp_path).context).run(WebUiTestsTest.request(tmp_path, classes=("MenuTests",)), lambda architectures: product)

        assert failure.value.message == f"node {WebUiTests.RUNNER} 9222 http://127.0.0.1:8000/ {tests} {output} MenuTests"
        assert WebUiTests.RUNNER.is_file()
        assert ended == ["browser", "server"]
        assert "--use-fake-device-for-media-stream" in flags, "The tests of an app open the camera and the microphone of the person who runs them."
        assert WebUiTests.STARTED.search("Running 3 UI tests.")
