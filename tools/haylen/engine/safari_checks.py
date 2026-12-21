from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.served_site import ServedSite
from haylen.engine.web_checks import WebChecks
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.apple_ui_runner import AppleUiRunner
from haylen.pipeline.ui_test_run import UiTestRun
from haylen.toolchains.apple_simulators import AppleSimulators


class SafariChecks:
    """The checks of the web in Safari of an iOS simulator, whose own rules decide what a page may do, such as when it writes the clipboard: the clipboard check of `engine/tests/data/web-clipboard`, whose XCUITest `engine/tests/web/safari/SafariClipboardTests.swift` the UI test runner of apps runs. The test opens the page in Safari, on the page and in the Worker mode, and taps the buttons of the app as a finger does. The simulator reaches the site that this Mac serves on its loopback address, which Safari treats as a secure context, and the pages draw through the first graphics API that starts. The run installs only the runner, which it uninstalls afterwards, and shuts down a simulator that it booted."""

    TESTS = Repository.ENGINE / "tests" / "web" / "safari"
    RUNNER = Repository.ENGINE_BUILDS / "safari-checks"
    # The identifier of the app of the page, after which the runner takes its own.
    IDENTIFIER = "com.haylen.app.webclipboard"
    SCHEME = "iOS"
    FAMILY = "iOS"
    # The bound of the uninstall of the runner.
    ANSWER_SECONDS = 60

    def __init__(self, context: ToolingContext, pipeline: AppPipeline) -> None:
        self.context = context
        self.checks = WebChecks(context, pipeline)

    def run(self, device: str | None) -> dict[str, object]:
        if Host.system() != "macos":
            raise UnsupportedTargetError(f'The checks of the web in Safari run on an iOS simulator, which needs macOS, and this machine runs "{Host.system()}".')
        site = self.checks.site(WebChecks.DATA / "web-clipboard")
        simulators = AppleSimulators(self.context)
        simulator = simulators.find(SafariChecks.FAMILY, device)
        with ServedSite(site) as served:
            self.generate(served.page())
            project = AppleUiRunner.simulator_project(SafariChecks.RUNNER, SafariChecks.SCHEME, simulator["udid"])
            self.context.terminal.step("Building the UI test runner of the checks of the web in Safari")
            self.context.process.run(AppleUiRunner.command("build-for-testing", *project))
            with simulators.use(simulator, SafariChecks.FAMILY):
                self.context.terminal.step(f'Running the clipboard check of the web on the page and in the Worker mode in Safari of the simulator "{simulator["name"]}"')
                try:
                    UiTestRun(self.context).run(AppleUiRunner.command("test-without-building", *project), self.context.environment)
                finally:
                    runner = AppleUiRunner.runner(SafariChecks.IDENTIFIER)
                    left = f'The UI test runner "{runner}" stays installed on the simulator "{simulator["name"]}". Uninstall it with "xcrun simctl uninstall {simulator["udid"]} {runner}".'
                    self.context.process.settle(["xcrun", "simctl", "uninstall", simulator["udid"], runner], seconds=SafariChecks.ANSWER_SECONDS, left=left)
        self.context.terminal.success(
            f'Safari of the simulator "{simulator["name"]}" refused the write of the clipboard that the app asked for on its own and took the ones that a tap on the copy button of the app and of its error screen asked for, on the page and in the Worker mode.'
        )
        return {"browser": "safari", "device": simulator["name"]}

    def generate(self, page: str) -> None:
        """Generates the runner with the tests of the checks and the address of the page, and no folder of screenshots, which the checks take none of."""
        SafariChecks.RUNNER.mkdir(parents=True, exist_ok=True)
        self.context.terminal.step(f"Generating the UI test runner of the checks of the web in Safari in `{Repository.shown(SafariChecks.RUNNER)}`")
        environment = AppleUiRunner.environment(self.context.environment, SafariChecks.TESTS, SafariChecks.RUNNER, SafariChecks.IDENTIFIER, "", page=page)
        AppleUiRunner.generate(self.context, SafariChecks.RUNNER, environment)
