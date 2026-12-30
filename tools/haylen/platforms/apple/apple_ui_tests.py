import datetime
import functools
import json
import plistlib
import re
from collections.abc import Callable, Mapping, Sequence
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.ui_test_request import UiTestRequest
from haylen.pipeline.apple_ui_runner import AppleUiRunner
from haylen.pipeline.device_farm_ui_tests import DeviceFarmUiTests
from haylen.pipeline.ui_test_folder import UiTestFolder
from haylen.pipeline.ui_test_run import UiTestRun
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.platforms.apple.mac_keyboard import MacKeyboard
from haylen.platforms.apple.simulator_content_size import SimulatorContentSize
from haylen.platforms.apple.simulator_menu import SimulatorMenu
from haylen.platforms.apple.ui_test_results import UiTestResults
from haylen.platforms.apple.unified_log import UnifiedLog
from haylen.platforms.apple.watch_app import WatchApp
from haylen.toolchains.apple_devices import AppleDevices
from haylen.toolchains.apple_simulators import AppleSimulators
from haylen.toolchains.xcode_provisioning import XcodeProvisioning


class AppleUiTests:
    """Runs the UI tests of an app on an iOS, tvOS or visionOS simulator or device, or on this Mac as a macOS or a Mac Catalyst app: the app builds for the target through the build that the pipeline hands the backend, and the XCUITest runner of `engine/tests/devices/apple/project.yml` builds with the Swift tests of the folder `ui-tests` of the app and drives the app, taps, clicks, keys, the remote and the system UI included. The runner of the Mac launches the app from the bundle that the run built, since a Mac installs no app for the tests. The run fails on a failed test, and on a simulator also on an error that the engine logged meanwhile, and a run that fails keeps its results through `UiTestResults`, with the diagnostics of a simulator and a sample of the app at each failure there. It uninstalls the app and the runner, and shuts down a simulator that it booted. The tests of `ui-tests/watchos` drive the watch app of a companion on the watch simulator paired with the iPhone simulator after the tests of the iPhone app, and the classes that a run names go to the runner whose folder holds the file of each class."""

    # The folder of the tests of the runner inside the folder of the UI tests of an app, with their language and their files.
    RUNNER = "apple"
    LANGUAGE = "Swift"
    PATTERN = "*.swift"
    SUFFIX = ".swift"
    # The folder of the tests of the watch app of a companion, which the runner of watchOS drives on the watch simulator paired with the iPhone simulator of the target that `WATCH_PHONE` names, with the target name of their results.
    WATCH_RUNNER = "watchos"
    WATCH_SCHEME = "watchOS"
    WATCH_PHONE = "ios-simulator"
    WATCH_TARGET = "watchos-simulator"
    # Each simulator platform of the UI tests with the scheme of the runner and the family of its simulators.
    PLATFORMS: ClassVar[dict[str, tuple[str, ...]]] = {"ios-simulator": ("iOS", "iOS"), "tvos-simulator": ("tvOS", "tvOS"), "visionos-simulator": ("visionOS", "xrOS")}
    # Each device platform of the UI tests with the scheme of the runner.
    DEVICES: ClassVar[dict[str, str]] = {"ios": "iOS", "tvos": "tvOS", "visionos": "visionOS"}
    # The targets of the apps of this Mac, which the runner of the Mac drives, since a Mac Catalyst app is an app of the Mac too.
    MACS = ("macos", "catalyst")
    MAC_SCHEME = "macOS"
    MAC_NAME = "this Mac"
    INPUT_SOURCE_FILE = "input-source"
    CONTENT_SIZE_FILE = "content-size"
    # The folder of the screenshots in the container of the runner on a device, which the run copies back.
    DEVICE_OUTPUT = "Library/Caches/ui-tests"
    # The name that Xcode suggests for a screenshot that a test attached to a result bundle as it exports it: the name of the attachment, its place and a unique identifier, and the extension of a PNG image. XCTest attaches its own screenshots as HEIC images and its descriptions of elements as text.
    ATTACHMENT_NAME = re.compile(r"^(?P<name>.+)_\d+_[0-9A-F-]{36}(?P<extension>\.png)$")
    # The development team in the signature of an app, as "codesign" describes it.
    TEAM = re.compile(r"^TeamIdentifier=(\w+)$", re.MULTILINE)
    # The label of the job of an app inside a simulator, which its identifier follows.
    APP_JOB = "UIKitApplication:"
    # The seconds that the run samples the app for as a test fails.
    SAMPLE_SECONDS = 3
    # The bound of each command that asks a simulator or a device a question, uninstalls an app or reads a signature, and of the copy of the screenshots from a device.
    ANSWER_SECONDS = 60
    COPY_SECONDS = 300
    # The preference of the keyboard of an iOS simulator that the run turns off while the tests run and gives back afterwards: that the keyboard of the system shrinks to its bar while a hardware keyboard is attached, since a simulator reports the keyboard of the Mac it runs on as one and the tests type as a person does on a phone.
    KEYBOARD_DOMAIN = "com.apple.keyboard.preferences"
    KEYBOARD_MINIMIZATION = "AutomaticMinimizationEnabled"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def generation(environment: Mapping[str, str], tests: Path, runner: Path, identifier: str, output: str, bundle: Path | None = None, simulator: bool = False) -> dict[str, str]:
        """The environment of XcodeGen, which writes the tests of the app into the project of the runner, its bundle identifier after the app, and the identifier of the app, the bundle that the runner of the Mac launches, the folder of the screenshots and, on a simulator, the file of its content size into the Info.plist of the runner."""
        app = "" if bundle is None else str(bundle)
        input_source = "" if bundle is None else str(AppleUiTests.input_source_file(runner))
        content_size = str(AppleUiTests.content_size_file(runner)) if simulator else ""
        return AppleUiRunner.environment(environment, tests, runner, identifier, output, app, input_source, content_size)

    @staticmethod
    def input_source_file(runner: Path) -> Path:
        """The file where the run of the Mac writes the input source that it selected for a test, which the runner reads in its sandbox to know that the selection happened."""
        return runner / AppleUiTests.INPUT_SOURCE_FILE

    @staticmethod
    def content_size_file(runner: Path) -> Path:
        """The file where a simulator run writes the content size category that it set for a test, which the runner reads to know that the simulator has it."""
        return runner / AppleUiTests.CONTENT_SIZE_FILE

    @staticmethod
    def mac_destination() -> str:
        """The destination of the runner of the Mac: this Mac, with the processor that the app builds for."""
        return f"platform=macOS,arch={Host.architecture()}"

    def signature(self, app: Path) -> str:
        """What "codesign --display --verbose=2" writes about the signature of an app, which it writes on its error output."""
        described = self.context.process.attempt(["codesign", "--display", "--verbose=2", app], seconds=AppleUiTests.ANSWER_SECONDS)
        if described.code != 0:
            raise BuildError(f"The signature of the app `{Repository.shown(app)}` cannot be read. Build and sign the app again.", details=described.error_text.strip())
        return described.error_text

    @staticmethod
    def team(description: str) -> str:
        """The development team that signed an app, from what "codesign --display --verbose=2" writes about it."""
        match = AppleUiTests.TEAM.search(description)
        if match is None or match[1] == "not":
            raise BuildError(
                'The app of the device carries no signature of a development team, so its UI test runner cannot be signed for it. Set the "team" of "platforms.apple" in `haylen.json`, and build the app again.'
            )
        return match[1]

    def run(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        """Runs the UI tests on the simulator, device or Mac of the target, or on the devices of Device Farm that the request names."""
        platform = request.product.target
        folder = request.product.app_folder
        if request.device_farm:
            DeviceFarmUiTests.require(platform)
        if Host.system() != "macos":
            raise UnsupportedTargetError(f'The UI tests of Apple platforms run with Xcode, which needs macOS, and this machine runs "{Host.system()}".')
        if platform in AppleUiTests.MACS and request.device is not None:
            raise UnsupportedTargetError(f'The UI tests of "{platform}" run on this Mac, so they take no "--device".')
        tests = UiTestFolder.tests(folder, AppleUiTests.RUNNER, AppleUiTests.LANGUAGE, AppleUiTests.PATTERN)
        watch_tests = UiTestFolder.optional(folder, AppleUiTests.WATCH_RUNNER, AppleUiTests.PATTERN)
        watch_classes = () if watch_tests is None else UiTestFolder.owned(watch_tests, AppleUiTests.SUFFIX, request.classes)
        phone_classes = tuple(name for name in request.classes if name not in watch_classes)

        # The default architectures of the Mac and of its simulators hold only the processor of this Mac.
        product = build(None)
        output = UiTestFolder.output(folder, platform)
        runner = Repository.ENGINE_BUILDS / f"{platform}-ui-tests"
        runner.mkdir(parents=True, exist_ok=True)
        self.context.terminal.step(f"Generating the UI test runner in `{Repository.shown(runner)}`")
        # The Info.plist of an app of the Mac sits in the folder "Contents" of its bundle.
        info = product.path / "Contents" / "Info.plist" if platform in AppleUiTests.MACS else product.path / "Info.plist"
        identifier = plistlib.loads(info.read_bytes())["CFBundleIdentifier"]
        # A runner on a simulator writes its screenshots into the folder of the app on this Mac, a runner on a device into its own container, and the runner of the Mac into its result bundle.
        screenshots = AppleUiTests.DEVICE_OUTPUT if platform in AppleUiTests.DEVICES else str(output)
        bundle = product.path if platform in AppleUiTests.MACS else None
        AppleUiRunner.generate(self.context, runner, AppleUiTests.generation(self.context.environment, tests, runner, identifier, screenshots, bundle, platform in AppleUiTests.PLATFORMS))

        if request.device_farm:
            return self.run_on_farm(product, runner, request.device_farm, UiTestFolder.farm_output(folder, "device-farm-ios"))
        watch_app = WatchApp.embedded(product.path)
        AppleUiTests.require_watch_app(platform, watch_app, watch_classes)
        runs = {**dict.fromkeys(AppleUiTests.DEVICES, self.run_on_device), **dict.fromkeys(AppleUiTests.MACS, self.run_on_mac)}
        run = runs.get(platform, self.run_on_simulator)
        result: dict[str, object] = {"app": str(folder), "target": platform, "screenshots": str(output)}
        if not request.classes or phone_classes:
            name = run(product, platform, request.device, runner, output, phone_classes)
            if any(output.iterdir()):
                self.context.terminal.info(f"The screenshots of the UI tests are in `{Repository.shown(output)}`.")
            self.context.terminal.success(f'The UI tests passed on "{name}".')
            result["device"] = name
        if watch_tests is None or (request.classes and not watch_classes):
            return result
        if platform != AppleUiTests.WATCH_PHONE or watch_app is None:
            self.context.terminal.info(AppleUiTests.left_out_watch_tests(platform, watch_tests))
            return result
        watch = self.run_watch_on_simulator(product, watch_app, request.device, request.watch, watch_tests, watch_classes)
        self.context.terminal.success(f'The UI tests of the watch app passed on "{watch}".')
        return {**result, "watch": watch}

    @staticmethod
    def require_watch_app(platform: str, watch_app: Path | None, classes: Sequence[str]) -> None:
        """Stops a run on an iPhone simulator that names classes of the tests of the watch app when the build of the app embeds none."""
        if classes and platform == AppleUiTests.WATCH_PHONE and watch_app is None:
            names = ", ".join(f'"{name}"' for name in classes)
            raise InvalidManifestError(
                f'The UI tests {names} drive the watch app, and this build of the app embeds none. Name the build profile whose plugins bring it with "--profile", or add the plugin whose "companionApp" does to "plugins" of "haylen.json".'
            )

    @staticmethod
    def left_out_watch_tests(platform: str, tests: Path) -> str:
        """The sentence that tells why a run left the tests of the watch app out and how to run them."""
        folder = Repository.shown(tests)
        if platform != AppleUiTests.WATCH_PHONE:
            return f'The UI tests of the watch app in `{folder}` run on the watch simulator paired with an iPhone simulator, so they run with "--target {AppleUiTests.WATCH_PHONE}".'
        return f'The UI tests of the watch app in `{folder}` did not run, since this build of the app embeds no watch app. Name the build profile whose plugins bring it with "--profile".'

    def run_watch_on_simulator(self, product: BuildProduct, watch_app: Path, device: str | None, requested: str | None, tests: Path, classes: Sequence[str]) -> str:
        """Runs the UI tests of the watch app of a companion on the watch simulator that `--watch` names among the watch simulators paired with the iPhone simulator, or else the one of its active pair, with the iPhone app installed on the iPhone simulator, since the watch app talks to it, such as with a message that wakes it. The runner of watchOS builds with the tests of `ui-tests/watchos` and drives the watch app by its bundle identifier. The run keeps the results of a failure as the other runs do, uninstalls the apps and the runner, and shuts down the simulators that it booted."""
        simulators = AppleSimulators(self.context)
        phone = simulators.find("iOS", device, IosDevices.of(product.prepared.product.app))
        watch = simulators.paired_watch(phone, requested)
        if watch is None:
            raise UnsupportedTargetError(
                f'The iPhone simulator "{phone["name"]}" pairs with no watch simulator, on which the UI tests of the watch app run. Pair one in the Devices and Simulators window of Xcode.'
            )
        phone_identifier = plistlib.loads((product.path / "Info.plist").read_bytes())["CFBundleIdentifier"]
        identifier = plistlib.loads((watch_app / "Info.plist").read_bytes())["CFBundleIdentifier"]
        runner = Repository.ENGINE_BUILDS / f"{AppleUiTests.WATCH_TARGET}-ui-tests"
        runner.mkdir(parents=True, exist_ok=True)
        output = UiTestFolder.output(product.prepared.product.app.folder, AppleUiTests.WATCH_TARGET)
        self.context.terminal.step(f"Generating the UI test runner of the watch app in `{Repository.shown(runner)}`")
        AppleUiRunner.generate(self.context, runner, AppleUiTests.generation(self.context.environment, tests, runner, identifier, str(output)))
        project = AppleUiRunner.simulator_project(runner, AppleUiTests.WATCH_SCHEME, watch["udid"])
        self.context.terminal.step("Building the UI test runner of the watch app")
        self.context.process.run(AppleUiRunner.command("build-for-testing", *project))

        results = UiTestResults(runner, AppleUiTests.WATCH_TARGET, watch["name"], classes, datetime.datetime.now())
        installed = ((phone, phone_identifier), (watch, identifier), (watch, AppleUiRunner.runner(identifier)))
        try:
            with simulators.use(phone, "iOS", results.folder), simulators.use(watch, AppleDevices.WATCH, results.folder):
                simulators.install(phone, "iOS", product.path)
                simulators.install(watch, AppleDevices.WATCH, watch_app)
                self.context.terminal.step(f'Running the UI tests of the watch app on the simulator "{watch["name"]}"')
                try:
                    UiTestRun(self.context, answer=results.record).run(AppleUiRunner.command("test-without-building", *project, classes, results.bundle), self.context.environment)
                finally:
                    for simulator, installed_identifier in installed:
                        left = f'The app "{installed_identifier}" stays installed on the simulator "{simulator["name"]}". Uninstall it with "xcrun simctl uninstall {simulator["udid"]} {installed_identifier}".'
                        self.context.process.settle(["xcrun", "simctl", "uninstall", simulator["udid"], installed_identifier], seconds=AppleUiTests.ANSWER_SECONDS, left=left)
        except BuildError as error:
            results.keep(error, self.context.terminal)
            raise
        results.discard()
        return str(watch["name"])

    def run_on_simulator(self, product: BuildProduct, platform: str, device: str | None, runner: Path, output: Path, classes: Sequence[str]) -> str:
        """Runs the tests on a simulator, which keeps the results of a failed run with the diagnostics of the simulator and a sample of the app at each failure. The runner builds for the simulator before the simulator boots, since a build needs no running simulator, so the simulator boots on a Mac that no longer compiles and the app installs as soon as the simulator is ready, instead of the simulator running for minutes while the runner builds, during which a runner of CI shut it down."""
        info = plistlib.loads((product.path / "Info.plist").read_bytes())
        scheme, family = AppleUiTests.PLATFORMS[platform]
        simulators = AppleSimulators(self.context)
        simulator = simulators.find(family, device, IosDevices.of(product.prepared.product.app))
        self.context.terminal.step("Building the UI test runner")
        self.context.process.run(AppleUiRunner.command("build-for-testing", *AppleUiRunner.simulator_project(runner, scheme, simulator["udid"])))

        results = UiTestResults(runner, platform, simulator["name"], classes, datetime.datetime.now())
        try:
            with simulators.use(simulator, family, results.folder):
                self.run_tests_on_simulator(product, info, simulators, simulator, scheme, family, runner, results, classes)
        except BuildError as error:
            results.keep(error, self.context.terminal)
            raise
        results.discard()
        return simulator["name"]

    def run_tests_on_simulator(
        self, product: BuildProduct, info: dict, simulators: AppleSimulators, simulator: dict, scheme: str, family: str, runner: Path, results: UiTestResults, classes: Sequence[str]
    ) -> None:
        udid = simulator["udid"]
        project = AppleUiRunner.simulator_project(runner, scheme, udid)
        simulators.install(simulator, family, product.path)
        self.context.terminal.step(f'Running the UI tests on the simulator "{simulator["name"]}"')
        phone = scheme == "iOS"
        minimization = self.keyboard_minimization(udid) if phone else None
        if phone:
            self.context.process.run(AppleUiTests.keyboard_command(udid, False))

        content_size = SimulatorContentSize(self.context.process, udid, AppleUiTests.content_size_file(runner))
        answer = functools.partial(self.answer_on_simulator, results, content_size, udid, simulator["name"], info["CFBundleIdentifier"])
        try:
            with UnifiedLog(self.context, info["CFBundleExecutable"], ["xcrun", "simctl", "spawn", udid]) as errors:
                UiTestRun(self.context, answer=answer).run(AppleUiRunner.command("test-without-building", *project, classes, results.bundle), self.context.environment)
        finally:
            content_size.settle(simulator["name"])
            if phone:
                left = f'The keyboard of the simulator "{simulator["name"]}" stays at its full size while a hardware keyboard is attached.'
                self.context.process.settle(AppleUiTests.keyboard_command(udid, minimization), seconds=AppleUiTests.ANSWER_SECONDS, left=left)
            for identifier in (info["CFBundleIdentifier"], AppleUiRunner.runner(info["CFBundleIdentifier"])):
                left = f'The app "{identifier}" stays installed on the simulator "{simulator["name"]}". Uninstall it with "xcrun simctl uninstall {udid} {identifier}".'
                self.context.process.settle(["xcrun", "simctl", "uninstall", udid, identifier], seconds=AppleUiTests.ANSWER_SECONDS, left=left)
        if errors:
            raise BuildError(f"The UI tests passed, but the engine logged {len(errors)} errors meanwhile, the first being: {errors[0]}")

    def answer_on_simulator(self, results: UiTestResults, content_size: SimulatorContentSize, udid: str, name: str, identifier: str, line: str) -> None:
        """Keeps the test that a line of the run ends as failed, samples the app when a line reports a failure as it happens, sets the content size of the simulator that a test asks for, and connects the CarPlay display again or locks the simulator when a test asks for it."""
        results.record(line)
        content_size.answer(line)
        if UiTestResults.FAILURE.search(line):
            self.sample_app(udid, identifier, results.folder)
        SimulatorMenu(self.context.process).answer(line, name)

    @staticmethod
    def answer_on_mac(results: UiTestResults, keyboard: MacKeyboard, line: str) -> None:
        """Keeps the test that a line of the run ends as failed, and answers the requests of the tests for the keyboard of the Mac."""
        results.record(line)
        keyboard.answer(line)

    @staticmethod
    def app_process(listing: str, identifier: str) -> int | None:
        """The process of an app in what "launchctl list" writes inside a simulator, where the job of an app takes a label that starts with its identifier, or None when the app does not run."""
        for line in listing.splitlines():
            fields = line.split("\t")
            if len(fields) == 3 and fields[0].isdigit() and fields[2].startswith(f"{AppleUiTests.APP_JOB}{identifier}["):
                return int(fields[0])
        return None

    def sample_app(self, udid: str, identifier: str, folder: Path) -> None:
        """Samples the threads of the app on a simulator as a test fails, while the app is still in the state that failed it, so a frame thread that stopped shows where it waits. The processes of a simulator run on the Mac, which samples them."""
        listing = self.context.process.attempt(["xcrun", "simctl", "spawn", udid, "launchctl", "list"], seconds=AppleUiTests.ANSWER_SECONDS)
        pid = AppleUiTests.app_process(listing.text, identifier)
        if pid is None:
            self.context.terminal.info("The app was not running when the test failed, so the run took no sample of it.")
            return
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / f"sample-{len(list(folder.glob('sample-*.txt'))) + 1}.txt"
        sampled = self.context.process.attempt(["sample", str(pid), str(AppleUiTests.SAMPLE_SECONDS), "-file", str(path)], seconds=AppleUiTests.SAMPLE_SECONDS + AppleUiTests.ANSWER_SECONDS)
        if sampled.code != 0:
            self.context.terminal.warning(f'The app could not be sampled as the test failed, since "sample" failed with exit code {sampled.code}.')
            return
        self.context.terminal.info(f"The sample of the app as the test failed is in `{Repository.shown(path)}`.")

    def keyboard_minimization(self, udid: str) -> bool | None:
        """The value of the preference that shrinks the keyboard of an iOS simulator while a hardware keyboard is attached, or None when the simulator has none."""
        command = ["xcrun", "simctl", "spawn", udid, "defaults", "read", AppleUiTests.KEYBOARD_DOMAIN, AppleUiTests.KEYBOARD_MINIMIZATION]
        read = self.context.process.attempt(command, seconds=AppleUiTests.ANSWER_SECONDS)
        return read.text.strip() == "1" if read.code == 0 else None

    @staticmethod
    def keyboard_command(udid: str, value: bool | None) -> list[str]:
        """The command that gives the preference that shrinks the keyboard of an iOS simulator a value, or deletes it for None."""
        command = ["xcrun", "simctl", "spawn", udid, "defaults"]
        if value is None:
            return [*command, "delete", AppleUiTests.KEYBOARD_DOMAIN, AppleUiTests.KEYBOARD_MINIMIZATION]
        return [*command, "write", AppleUiTests.KEYBOARD_DOMAIN, AppleUiTests.KEYBOARD_MINIMIZATION, "-bool", "YES" if value else "NO"]

    def run_on_mac(self, product: BuildProduct, platform: str, device: str | None, runner: Path, output: Path, classes: Sequence[str]) -> str:
        """Runs the tests on this Mac, which takes no device. The runner launches the app from the bundle that the run built and ends it after each test, so nothing installs or stays. Its clicks and keys reach the app in front, so the Mac runs nothing else meanwhile, such as on a runner of continuous integration, and the run holds the keys and selects the input sources that a test asks for through `MacKeyboard`, and gives the Mac back its input sources as the run ends. The runner of the Mac runs in a sandbox that writes nowhere outside its container, so its screenshots are attachments of the result bundle of the run, which the run exports into the folder of the screenshots, also when the tests failed."""
        project = (runner / "HaylenUITests.xcodeproj", AppleUiTests.MAC_SCHEME, AppleUiTests.mac_destination(), runner / "derived")
        self.context.terminal.step("Building the UI test runner of the Mac")
        self.context.process.run(AppleUiRunner.command("build-for-testing", *project))
        self.context.terminal.step(f'Running the UI tests of "{product.prepared.product.app.name}" on this Mac')
        results = UiTestResults(runner, platform, AppleUiTests.MAC_NAME, classes, datetime.datetime.now())
        attachments = runner / "attachments"
        keyboard = MacKeyboard(AppleUiTests.input_source_file(runner), self.context.clock)

        answer = functools.partial(AppleUiTests.answer_on_mac, results, keyboard)
        try:
            UiTestRun(self.context, answer=answer).run(AppleUiRunner.command("test-without-building", *project, classes, results.bundle), self.context.environment)
        except BaseException as error:
            self.clean_up_failed_mac_run(keyboard, results.bundle, attachments, output)
            if isinstance(error, BuildError):
                results.keep(error, self.context.terminal)
            raise
        keyboard.restore()
        self.export_screenshots(results.bundle, attachments, output)
        results.discard()
        return AppleUiTests.MAC_NAME

    def clean_up_failed_mac_run(self, keyboard: MacKeyboard, results: Path, attachments: Path, output: Path) -> None:
        """Gives the Mac back its input sources and exports the screenshots of a run that failed or stopped, the screenshots only when the runner wrote a result bundle. What fails here only warns, so the failure of the run stays its error, and the screenshots stay in the result bundle."""
        try:
            keyboard.restore()
        except BuildError as error:
            self.context.terminal.warning(str(error))
        if not results.exists():
            return
        try:
            self.export_screenshots(results, attachments, output)
        except BuildError as error:
            self.context.terminal.warning(f"The screenshots of the UI tests stay in `{Repository.shown(results)}`, since they could not be exported: {error}")

    def export_screenshots(self, results: Path, attachments: Path, output: Path) -> None:
        """Exports the attachments of a result bundle and moves the screenshots that the tests added into the folder of the screenshots under the names the tests gave them."""
        Folders.remove(attachments)
        self.context.process.run(["xcrun", "xcresulttool", "export", "attachments", "--path", results, "--output-path", attachments])
        manifest = json.loads((attachments / "manifest.json").read_text(encoding="utf-8"))
        for test in manifest:
            for attachment in test["attachments"]:
                name = AppleUiTests.attachment_name(attachment["suggestedHumanReadableName"])
                if name is not None and not attachment["isAssociatedWithFailure"]:
                    (attachments / attachment["exportedFileName"]).replace(output / name)
        Folders.remove(attachments)

    @staticmethod
    def attachment_name(suggested: str) -> str | None:
        """The file name of a screenshot that a test attached from the name that Xcode suggests for it, or None for another attachment."""
        match = AppleUiTests.ATTACHMENT_NAME.match(suggested)
        return None if match is None else match["name"] + match["extension"]

    def run_on_device(self, product: BuildProduct, platform: str, device: str | None, runner: Path, output: Path, classes: Sequence[str]) -> str:
        """Runs the tests on a device, which gives the Mac no stream of its unified log, so the checks of the tests are the results. The tests write their screenshots into the container of the runner on the device, which the run copies back."""
        info = plistlib.loads((product.path / "Info.plist").read_bytes())
        target = AppleDevices(self.context).device(device, platform)
        signature = self.signature(product.path)
        project = (runner / "HaylenUITests.xcodeproj", AppleUiTests.DEVICES[platform], f"id={target.identifier}", runner / "derived")
        self.context.terminal.step(f'Building the UI test runner for "{target.name}"')
        team = AppleUiTests.team(signature)
        self.provisioning(product).run([*AppleUiRunner.command("build-for-testing", *project), *AppleUiRunner.signing(team)], team)
        devicectl = ["xcrun", "devicectl", "device"]
        self.context.terminal.step(f'Installing the app on "{target.name}"')
        self.context.process.run([*devicectl, "install", "app", "--device", target.identifier, product.path])
        self.context.terminal.step(f'Running the UI tests on "{target.name}"')
        results = UiTestResults(runner, platform, target.name, classes, datetime.datetime.now())
        try:
            UiTestRun(self.context, answer=results.record).run(AppleUiRunner.command("test-without-building", *project, classes, results.bundle), self.context.environment)
        except BuildError as error:
            results.keep(error, self.context.terminal)
            raise
        finally:
            devices = AppleDevices(self.context)
            devices.copy_from_app(target.identifier, AppleUiRunner.runner(info["CFBundleIdentifier"]), AppleUiTests.DEVICE_OUTPUT, output)
            for identifier in (info["CFBundleIdentifier"], AppleUiRunner.runner(info["CFBundleIdentifier"])):
                devices.uninstall(target.identifier, identifier)
        results.discard()
        return target.name

    def provisioning(self, product: BuildProduct) -> XcodeProvisioning:
        """What Xcode may change in the account of the team while it signs the runner, which the app chooses for its own signing."""
        prepared = product.prepared
        return AppleProject(self.context, prepared.product, ApplePlatform.named(prepared.product.target_name), prepared.folders).provisioning()

    def run_on_farm(self, product: BuildProduct, runner: Path, devices: Sequence[str], output: Path) -> dict[str, object]:
        """Runs the tests on the iPhones and iPads of Device Farm: the runner builds for any iOS device with the team of the app, and the app and the runner go to Device Farm as IPA files."""
        built = AppleUiRunner.build_for_any_device(self.context, runner, AppleUiTests.team(self.signature(product.path)), self.provisioning(product))
        packages = AppleUiRunner.packages(runner)
        app = AppleUiRunner.package(product.path, packages / "app.ipa")
        tests = AppleUiRunner.package(built, packages / "runner.ipa")
        return DeviceFarmUiTests(self.context).run("ios", app, tests, devices, output)
