import zipfile
from collections.abc import Mapping
from pathlib import Path

from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.xcodegen import XcodeGen


class AppleUiRunner:
    """The XCUITest runner of `engine/tests/ui/apple/project.yml`, which XcodeGen generates with the Swift tests of a folder and whose Info.plist names the app it drives, so the runner needs nothing from the command that runs it, as on the iPhones and iPads of AWS Device Farm. The UI tests of apps and the benchmarks of the engine on Device Farm drive their apps through it."""

    PROJECT = Repository.ENGINE / "tests" / "ui" / "apple"
    BUNDLE_SUFFIX = ".uitests"

    @staticmethod
    def bundle(identifier: str) -> str:
        """The bundle identifier of the UI tests of the app of the identifier."""
        return f"{identifier}{AppleUiRunner.BUNDLE_SUFFIX}"

    @staticmethod
    def signing(team: str) -> list[str]:
        """The settings that sign the runner of a device for the development team of the app, whose profiles Xcode makes as it builds."""
        return ["-allowProvisioningUpdates", f"DEVELOPMENT_TEAM={team}", "CODE_SIGN_STYLE=Automatic", "CODE_SIGN_IDENTITY=Apple Development"]

    @staticmethod
    def environment(environment: Mapping[str, str], tests: Path, runner: Path, identifier: str, output: str, app: str = "", input_source: str = "", content_size: str = "") -> dict[str, str]:
        """The environment of XcodeGen, which writes the tests into the project of the runner, its bundle identifier after the app, and the identifier of the app, the bundle that the runner of the Mac launches, the folder of the screenshots, the file of the input source of the Mac and the file of the content size of a simulator into the Info.plist of the runner."""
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
        }

    @staticmethod
    def generate(context: ToolingContext, runner: Path, environment: Mapping[str, str]) -> None:
        """Generates the project of the runner into its folder with the environment of XcodeGen."""
        command = [XcodeGen.path(context), "generate", "--quiet", "--spec", AppleUiRunner.PROJECT / "project.yml", "--project", runner]
        context.process.run(command, env=environment)

    @staticmethod
    def build_for_any_device(context: ToolingContext, runner: Path, team: str) -> Path:
        """Builds the iOS runner of a generated project for any iOS device, signed for the team, and returns its app."""
        derived = runner / "derived"
        build = ["xcodebuild", "build-for-testing", "-project", runner / "HaylenUITests.xcodeproj", "-scheme", "iOS", "-destination", "generic/platform=iOS", "-derivedDataPath", derived]
        context.terminal.step("Building the UI test runner for any iOS device")
        context.process.run([*build, *AppleUiRunner.signing(team)])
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
