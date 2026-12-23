import re
from collections.abc import Callable, Mapping, Sequence
from pathlib import Path

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.served_site import ServedSite
from haylen.model.build_product import BuildProduct
from haylen.model.ui_test_request import UiTestRequest
from haylen.pipeline.device_farm_ui_tests import DeviceFarmUiTests
from haylen.pipeline.ui_test_folder import UiTestFolder
from haylen.pipeline.ui_test_run import UiTestRun
from haylen.toolchains.emscripten import Emscripten


class WebUiTests:
    """Runs the UI tests of an app on the web: its site builds through the build that the pipeline hands the backend, a headless browser that draws through SwiftShader opens the served page again for each test, and `engine/tests/devices/web/ui-tests-run.mjs` runs the JavaScript tests of the folder `ui-tests/web` of the app. They drive the page through its accessibility tree, which the browser gives screen readers, and through the mouse and the keys of the debugging protocol of the browser. The run fails on a failed test and keeps the screenshots of the tests."""

    RUNNER = Repository.ENGINE / "tests" / "devices" / "web" / "ui-tests-run.mjs"
    # The folder of the tests of the runner inside the folder of the UI tests of an app, with their language and their files.
    FOLDER = "web"
    LANGUAGE = "JavaScript"
    PATTERN = "*-tests.mjs"
    # The flag that gives the pages a camera and a microphone that Chrome simulates in place of those of the machine, so no test opens the camera of a person or hears their room. The permissions of the site still decide whether a page reaches them, as they do for real devices.
    SIMULATED_MEDIA = "--use-fake-device-for-media-stream"
    # The line of the runner that starts the tests, which the bound of the start of the run waits for.
    STARTED = re.compile(r"^Running \d+ UI tests\.")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def command(port: int, address: str, tests: Path, output: Path, classes: Sequence[str] = ()) -> list[str]:
        """The command of the runner, which runs the classes that `classes` names alone or every class of the folder."""
        return [str(Emscripten.node()), str(WebUiTests.RUNNER), str(port), address, str(tests), str(output), *classes]

    def run(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        if request.device is not None:
            raise UnsupportedTargetError('The UI tests of "web" open the page of the app in a headless browser of this machine, so they take no "--device".')
        if request.device_farm:
            DeviceFarmUiTests.require(request.product.target)
        folder = request.product.app_folder
        tests = UiTestFolder.tests(folder, WebUiTests.FOLDER, WebUiTests.LANGUAGE, WebUiTests.PATTERN)

        product = build(None)
        output = UiTestFolder.output(folder, WebUiTests.FOLDER)
        name = product.prepared.product.app.name
        self.context.terminal.step(f'Running the UI tests of "{name}" in a headless browser')
        browser = HeadlessBrowser(self.context, (*HeadlessBrowser.software_gpu(), WebUiTests.SIMULATED_MEDIA), f'the UI tests of "{name}"')
        with ServedSite(product.path) as served, browser as port:
            UiTestRun(self.context, WebUiTests.STARTED).run(WebUiTests.command(port, served.page(), tests, output, request.classes), self.context.environment)
        if any(output.iterdir()):
            self.context.terminal.info(f"The screenshots of the UI tests are in `{Repository.shown(output)}`.")
        self.context.terminal.success("The UI tests passed in the headless browser.")
        return {"app": str(folder), "target": request.product.target, "device": "headless browser", "screenshots": str(output)}
