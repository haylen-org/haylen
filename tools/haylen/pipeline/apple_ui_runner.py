import zipfile
from collections.abc import Mapping, Sequence
from pathlib import Path

from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.xcode_provisioning import XcodeProvisioning
from haylen.toolchains.xcodegen import XcodeGen


class AppleUiRunner:
    """The XCUITest runner of `engine/tests/devices/apple/project.yml`, which XcodeGen generates with the Swift tests of a folder and whose Info.plist names the app it drives, so the runner needs nothing from the command that runs it, as on the iPhones and iPads of AWS Device Farm. The UI tests of apps, the benchmarks of the engine on Device Farm and the checks of the web in Safari of the iOS simulator drive their apps and pages through it."""

    PROJECT = Repository.ENGINE / "tests" / "devices" / "apple"
    # The UI tests of an app take its identifier with ".uitests", as Xcode names the UI tests of an app, and Xcode names their runner after them with ".xctrunner", so the runners of two apps never replace each other on a device.
    BUNDLE_SUFFIX = ".uitests"
    RUNNER_SUFFIX = ".xctrunner"
    # The longest that one UI test runs before xcodebuild stops it, so a gesture that the system never finishes fails the test instead of the run waiting forever.
    TEST_SECONDS = 600

    @staticmethod
    def bundle(identifier: str) -> str:
        """The bundle identifier of the UI tests of the app of the identifier."""
        return f"{identifier}{AppleUiRunner.BUNDLE_SUFFIX}"

    @staticmethod
    def command(action: str, project: Path, scheme: str, destination: str, derived: Path, classes: Sequence[str] = (), results: Path | None = None) -> list[object]:
        """The command that builds the runner of a scheme with "build-for-testing", or runs its tests on the destination with "test-without-building", a simulator or a device by its identifier or this Mac by its processor, whose output holds only the tests, the classes that it names alone or every class, into the result bundle that `results` names or one of its own. The target of the runner of each platform takes the name of its scheme."""
        command: list[object] = ["xcodebuild", action, "-project", project, "-scheme", scheme, "-destination", destination, "-derivedDataPath", derived]
        if action == "test-without-building":
            command += ["-test-timeouts-enabled", "YES", "-maximum-test-execution-time-allowance", str(AppleUiRunner.TEST_SECONDS), "-collect-test-diagnostics", "never"]
            command += [f"-only-testing:{scheme}/{name}" for name in classes]
            if results is not None:
                command += ["-resultBundlePath", results]
        return command

    @staticmethod
    def runner(identifier: str) -> str:
        """The bundle identifier of the runner that Xcode makes from the UI tests of the app of the identifier, which a device installs next to the app."""
        return f"{AppleUiRunner.bundle(identifier)}{AppleUiRunner.RUNNER_SUFFIX}"

    @staticmethod
    def simulator_project(runner: Path, scheme: str, udid: str) -> tuple[Path, str, str, Path]:
        """The project of the runner, its scheme, the simulator by its identifier and the derived data, which the build and the run of the runner on a simulator share."""
        return runner / "HaylenUITests.xcodeproj", scheme, f"id={udid}", runner / "derived"

    @staticmethod
    def signing(team: str) -> list[str]:
        """The settings that sign the runner of a device for the development team of the app."""
        return [f"DEVELOPMENT_TEAM={team}", "CODE_SIGN_STYLE=Automatic", "CODE_SIGN_IDENTITY=Apple Development"]

    @staticmethod
    def environment(
        environment: Mapping[str, str], tests: Path, runner: Path, identifier: str, output: str, app: str = "", input_source: str = "", content_size: str = "", page: str = ""
    ) -> dict[str, str]:
        """The environment of XcodeGen, which writes the tests into the project of the runner, its bundle identifier after the app, and the identifier of the app, the bundle that the runner of the Mac launches, the folder of the screenshots, the file of the input source of the Mac, the file of the content size of a simulator and the address of the page that the checks of the web open in Safari into the Info.plist of the runner."""
        return {
            **environment,
            "HAYLEN_UI_TESTS": str(tests),
            "HAYLEN_UI_RUNNER": str(runner),
            "HAYLEN_UI_BUNDLE": AppleUiRunner.bundle(identifier),
            "HAYLEN_UI_APP": identifier,
            "HAYLEN_UI_APP_PATH": app,
            "HAYLEN_UI_OUTPUT": output,
            "HAYLEN_UI_INPUT_SOURCE": input_source,
            "HAYLEN_UI_CONTENT_SIZE": content_size,
            "HAYLEN_UI_PAGE": page,
        }

    @staticmethod
    def generate(context: ToolingContext, runner: Path, environment: Mapping[str, str]) -> None:
        """Generates the project of the runner into its folder with the environment of XcodeGen."""
        command = [XcodeGen.path(context), "generate", "--quiet", "--spec", AppleUiRunner.PROJECT / "project.yml", "--project", runner]
        context.process.run(command, env=environment)

    @staticmethod
    def build_for_any_device(context: ToolingContext, runner: Path, team: str, provisioning: XcodeProvisioning) -> Path:
        """Builds the iOS runner of a generated project for any iOS device, signed for the team, and returns its app."""
        derived = runner / "derived"
        build = ["xcodebuild", "build-for-testing", "-project", runner / "HaylenUITests.xcodeproj", "-scheme", "iOS", "-destination", "generic/platform=iOS", "-derivedDataPath", derived]
        context.terminal.step("Building the UI test runner for any iOS device")
        provisioning.run([*build, *AppleUiRunner.signing(team)], team)
        return next((derived / "Build" / "Products").glob("*-iphoneos/*-Runner.app"))

    @staticmethod
    def packages(runner: Path) -> Path:
        """The empty folder of the IPA files of a run on Device Farm."""
        folder = runner / "device-farm"
        Folders.remove(folder)
        folder.mkdir(parents=True)
        return folder

    @staticmethod
    def package(bundle: Path, ipa: Path) -> Path:
        """Packs an app into an IPA file, the app under the folder `Payload` of a zip file, as Device Farm takes it."""
        with zipfile.ZipFile(ipa, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(bundle.rglob("*")):
                archive.write(path, Path("Payload") / bundle.name / path.relative_to(bundle))
        return ipa
