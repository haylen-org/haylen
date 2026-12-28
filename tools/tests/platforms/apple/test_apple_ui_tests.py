import datetime
import functools
import io
import json
import plistlib
import re
import types
from pathlib import Path

import pytest

from haylen.core.clock import Clock
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.ui_test_request import UiTestRequest
from haylen.pipeline.apple_ui_runner import AppleUiRunner
from haylen.pipeline.ui_test_run import UiTestRun
from haylen.platforms.apple.apple_ui_tests import AppleUiTests
from haylen.platforms.apple.mac_keyboard import MacKeyboard
from haylen.platforms.apple.ui_test_results import UiTestResults
from haylen.platforms.apple.unified_log import UnifiedLog
from haylen.toolchains.xcodegen import XcodeGen
from tests.support.phone_simulator import PhoneSimulator
from tests.support.recorded_commands import RecordedCommands


class AppleUiTestsTest:
    """The UI tests of Apple platforms run the scheme of their platform on one simulator or device with the identifier of the app, or on this Mac with the bundle of the app, the runner of a device carries the signature of the team of the app, an iOS simulator run gives the keyboard setting it changed its value back, a run stops before anything builds on a request that it cannot serve, a simulator run fails on the errors that the engine logs meanwhile, a failed run keeps its results in a folder of its own, and a failure on a simulator samples the app."""

    def test_the_runner_runs_the_scheme_of_the_platform_and_its_info_names_the_app(self):
        project = (Path("/build/HaylenUITests.xcodeproj"), "visionOS", "id=SIMULATOR-ID", Path("/build/derived"))
        common = ["-project", str(Path("/build/HaylenUITests.xcodeproj")), "-scheme", "visionOS", "-destination", "id=SIMULATOR-ID", "-derivedDataPath", str(Path("/build/derived"))]
        assert [str(part) for part in AppleUiRunner.command("build-for-testing", *project)] == ["xcodebuild", "build-for-testing", *common]
        limits = ["-test-timeouts-enabled", "YES", "-maximum-test-execution-time-allowance", "600", "-collect-test-diagnostics", "never"]
        assert [str(part) for part in AppleUiRunner.command("test-without-building", *project)] == ["xcodebuild", "test-without-building", *common, *limits]
        only = ["-only-testing:visionOS/MenuTests", "-only-testing:visionOS/CameraTests"]
        assert [str(part) for part in AppleUiRunner.command("test-without-building", *project, ["MenuTests", "CameraTests"])] == ["xcodebuild", "test-without-building", *common, *limits, *only]
        env = AppleUiTests.generation({"HOME": "/Users/me"}, Path("/app/ui-tests/apple"), Path("/build/runner"), "com.haylen.app.tests", "/build/screenshots")
        assert env == {
            "HOME": "/Users/me",
            "HAYLEN_UI_TESTS": str(Path("/app/ui-tests/apple")),
            "HAYLEN_UI_RUNNER": str(Path("/build/runner")),
            "HAYLEN_UI_BUNDLE": "com.haylen.app.tests.uitests",
            "HAYLEN_UI_APP": "com.haylen.app.tests",
            "HAYLEN_UI_APP_PATH": "",
            "HAYLEN_UI_OUTPUT": "/build/screenshots",
            "HAYLEN_UI_INPUT_SOURCE": "",
            "HAYLEN_UI_CONTENT_SIZE": "",
            "HAYLEN_UI_PAGE": "",
        }
        simulator = AppleUiTests.generation({}, Path("/app/ui-tests/apple"), Path("/build/runner"), "com.haylen.app.tests", "/build/screenshots", simulator=True)
        assert simulator["HAYLEN_UI_CONTENT_SIZE"] == str(Path("/build/runner/content-size"))
        mac = AppleUiTests.generation({}, Path("/app/ui-tests/apple"), Path("/build/runner"), "com.haylen.app.tests", "/build/screenshots", Path("/build/products/Tests.app"))
        assert mac["HAYLEN_UI_APP_PATH"] == str(Path("/build/products/Tests.app"))
        assert mac["HAYLEN_UI_INPUT_SOURCE"] == str(Path("/build/runner/input-source"))
        assert mac["HAYLEN_UI_CONTENT_SIZE"] == ""

    @staticmethod
    def export(recorded: RecordedCommands, attachments: Path, command: list, **options: object) -> None:
        """Records the export of the attachments of a result bundle and writes what xcresulttool exports: a screenshot that a test took, one that a failure took and their manifest."""
        recorded.run(command, **options)
        attachments.mkdir()
        (attachments / "A.png").write_bytes(b"typed")
        (attachments / "B.png").write_bytes(b"failure")
        typed = {"exportedFileName": "A.png", "suggestedHumanReadableName": "mac-text-typed_0_F94D26F7-1A0F-4684-8E9F-28323BDE0082.png", "isAssociatedWithFailure": False}
        failure = {"exportedFileName": "B.png", "suggestedHumanReadableName": "mac-pasted_1_A2876D28-5DAC-4DC1-AF86-A41E51F9C697.png", "isAssociatedWithFailure": True}
        (attachments / "manifest.json").write_text(json.dumps([{"testIdentifier": "MacTextInputTests/testTyping()", "attachments": [typed, failure]}]), encoding="utf-8")

    @staticmethod
    def fail(command: list, **options: object) -> None:
        raise BuildError('The command "xcrun" failed with exit code 1.')

    class SilentLog:
        """Stands for the relay of the unified log of the app, which reads no simulator in the test and finds no error."""

        def __init__(self, *_: object) -> None:
            self.errors: list[str] = []

        def __enter__(self) -> list[str]:
            return self.errors

        def __exit__(self, *_: object) -> None:
            return None

    @staticmethod
    def record_tool(recorded: RecordedCommands, command: list, **options: object) -> Process.Answer:
        """Records a command whose failure is an answer, such as the read of a preference of the keyboard, which finds none, or the removal of the app."""
        recorded.run(command)
        return Process.Answer(1, b"", b"")

    @staticmethod
    def record_tests(run: UiTestRun, recorded: RecordedCommands, command: list, environment: dict[str, str]) -> list[str]:
        """Records the run of the tests of xcodebuild, which pass."""
        recorded.run(command)
        return []

    def test_a_simulator_run_builds_the_runner_before_it_boots_the_simulator_and_installs_once_it_is_ready(self, tmp_path, monkeypatch):
        # A simulator that the run booted may shut down while the runner builds for minutes, such as on a runner of CI, so the app would find it off.
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch)
        monkeypatch.setattr("haylen.platforms.apple.apple_ui_tests.UnifiedLog", AppleUiTestsTest.SilentLog)
        monkeypatch.setattr(UiTestRun, "run", functools.partialmethod(AppleUiTestsTest.record_tests, recorded))
        monkeypatch.setattr(recorded.context.process, "attempt", functools.partial(AppleUiTestsTest.record_tool, recorded))
        app = tmp_path / "Tests.app"
        app.mkdir()
        (app / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "com.haylen.app.tests", "CFBundleExecutable": "Tests"}))
        product = types.SimpleNamespace(path=app, prepared=types.SimpleNamespace(product=types.SimpleNamespace(app=types.SimpleNamespace(platforms={}))))
        (tmp_path / "runner").mkdir()
        name = AppleUiTests(recorded.context).run_on_simulator(product, "ios-simulator", "PHONE", tmp_path / "runner", tmp_path / "screenshots", [])
        assert name == "iPhone 18 Pro"

        steps = [
            command[:3]
            for command in recorded.commands
            if command[:2] in (["xcodebuild", "build-for-testing"], ["xcodebuild", "test-without-building"]) or command[2:3] in (["boot"], ["bootstatus"], ["spawn"], ["install"])
        ]
        steps = [step for index, step in enumerate(steps) if step not in steps[:index]]
        assert steps == [
            ["xcodebuild", "build-for-testing", "-project"],
            ["xcrun", "simctl", "boot"],
            ["xcrun", "simctl", "bootstatus"],
            ["xcrun", "simctl", "spawn"],
            ["xcrun", "simctl", "install"],
            ["xcodebuild", "test-without-building", "-project"],
        ]
        wait = next(command for command in recorded.commands if command[2:3] == ["spawn"])
        assert wait[:6] == ["xcrun", "simctl", "spawn", "PHONE", "log", "show"]
        assert recorded.commands[-1] == ["xcrun", "simctl", "shutdown", "PHONE"]

    def test_the_runner_of_the_mac_keeps_its_screenshots_in_its_result_bundle_under_the_names_of_the_tests(self, tmp_path):
        project = (Path("/build/HaylenUITests.xcodeproj"), "macOS", "platform=macOS,arch=arm64", Path("/build/derived"))
        command = AppleUiRunner.command("test-without-building", *project, ["MacTextInputTests"], Path("/build/results/macos/tests.xcresult"))
        assert [str(part) for part in command[-2:]] == ["-resultBundlePath", str(Path("/build/results/macos/tests.xcresult"))]
        assert AppleUiTests.attachment_name("mac-text-typed_0_F94D26F7-1A0F-4684-8E9F-28323BDE0082.png") == "mac-text-typed.png"
        assert AppleUiTests.attachment_name("Screenshot at failure.png") is None
        assert AppleUiTests.attachment_name("Debug description for `Any (First Match)`_0_673AA5DB-655A-4A79-AA1E-C275192DDF41.txt") is None
        assert AppleUiTests.attachment_name("App UI hierarchy for com.haylen_0_7E4CC8AB-4832-4597-9ADE-9504291B7D70.tests") is None
        spec = (AppleUiRunner.PROJECT / "project.yml").read_text(encoding="utf-8")
        mac = spec[spec.index("  macOS:\n    type: bundle.ui-testing") : spec.index("schemes:")]
        assert "HaylenUIOutput" not in mac

        recorded = RecordedCommands(tmp_path)
        attachments = tmp_path / "attachments"
        output = tmp_path / "screenshots"
        output.mkdir()
        recorded.context.process.run = functools.partial(AppleUiTestsTest.export, recorded, attachments)
        AppleUiTests(recorded.context).export_screenshots(tmp_path / "macos.xcresult", attachments, output)
        assert [path.name for path in output.iterdir()] == ["mac-text-typed.png"]
        assert (output / "mac-text-typed.png").read_bytes() == b"typed"
        assert not attachments.exists()
        assert recorded.commands == [["xcrun", "xcresulttool", "export", "attachments", "--path", str(tmp_path / "macos.xcresult"), "--output-path", str(attachments)]]

    def test_a_failed_export_after_failed_mac_tests_only_warns_so_the_failure_of_the_tests_stays(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        results = tmp_path / "macos.xcresult"
        results.mkdir()
        recorded.context.process.run = AppleUiTestsTest.fail
        AppleUiTests(recorded.context).clean_up_failed_mac_run(MacKeyboard(tmp_path / "input-source", Clock()), results, tmp_path / "attachments", tmp_path)
        assert "could not be exported" in recorded.output.getvalue()
        AppleUiTests(recorded.context).clean_up_failed_mac_run(MacKeyboard(tmp_path / "input-source", Clock()), tmp_path / "missing.xcresult", tmp_path / "attachments", tmp_path)

    def test_a_failed_run_keeps_its_results_in_a_folder_of_its_own_that_names_the_device_and_the_tests(self, tmp_path):
        # A run that failed lost its result bundle and the log of its simulator to the runs that came after it, so the cause of a stop of the app at its start could not be read.
        started = datetime.datetime(2026, 11, 27, 3, 4, 5)
        results = UiTestResults(tmp_path, "tvos-simulator", "Apple TV 4K (3rd generation)", ["RemoteTextInputTests"], started)
        assert results.folder == tmp_path / "results" / "2026-11-27-03-04-05-apple-tv-4k-3rd-generation"
        assert results.bundle == results.folder / "tests.xcresult"
        command = AppleUiRunner.command("test-without-building", Path("/runner.xcodeproj"), "tvOS", "id=TV", Path("/derived"), ["RemoteTextInputTests"], results.bundle)
        assert [str(part) for part in command[-2:]] == ["-resultBundlePath", str(results.bundle)]
        failure = "/tests/HaylenUiTestCase.swift:83: error: -[HaylenUITests.RemoteTextInputTests testTheKeyboardOfTheSystemTypesIntoTheSearch] : Failed to get matching snapshots: Timed out while evaluating UI query."
        assert UiTestResults.FAILURE.search(failure)
        assert not UiTestResults.FAILURE.search("Test Case '-[HaylenUITests.RemoteTextInputTests testTheKeyboardOfTheSystemTypesIntoTheSearch]' started.")
        for line in (
            "Test Case '-[HaylenUITests.MenuTests testTheMenuOpens]' passed (3.1 seconds).",
            "Test Case '-[HaylenUITests.RemoteTextInputTests testTheKeyboardOfTheSystemTypesIntoTheSearch]' failed (99.697 seconds).",
        ):
            results.record(line)
        output = io.StringIO()
        results.keep(BuildError('The command "xcodebuild" failed with exit code 65.'), Terminal(output, output, {}, tmp_path / "test.log"))
        run = json.loads((results.folder / "run.json").read_text(encoding="utf-8"))
        assert run == {
            "target": "tvos-simulator",
            "device": "Apple TV 4K (3rd generation)",
            "classes": ["RemoteTextInputTests"],
            "failed": ["RemoteTextInputTests.testTheKeyboardOfTheSystemTypesIntoTheSearch"],
            "error": 'The command "xcodebuild" failed with exit code 65.',
        }
        later = UiTestResults(tmp_path, "tvos-simulator", "Apple TV 4K (3rd generation)", [], started + datetime.timedelta(minutes=3))
        later.folder.mkdir(parents=True)
        later.discard()
        assert [path.name for path in (tmp_path / "results").iterdir()] == [results.folder.name]

    def test_a_failure_on_a_simulator_samples_the_app_that_runs_there(self, tmp_path):
        listing = "PID\tStatus\tLabel\n412\t0\tcom.apple.SpringBoard\n977\t0\tUIKitApplication:com.haylen.app.tests[6c1d][rb-legacy]\n-\t0\tUIKitApplication:com.haylen.app.other[1a2b][rb-legacy]\n"
        assert AppleUiTests.app_process(listing, "com.haylen.app.tests") == 977
        assert AppleUiTests.app_process(listing, "com.haylen.app.other") is None
        assert AppleUiTests.app_process(listing, "com.haylen") is None
        recorded = RecordedCommands(tmp_path, answer=lambda command: listing)
        AppleUiTests(recorded.context).sample_app("TV", "com.haylen.app.tests", tmp_path / "run")
        assert recorded.commands == [["xcrun", "simctl", "spawn", "TV", "launchctl", "list"], ["sample", "977", "3", "-file", str(tmp_path / "run" / "sample-1.txt")]]

    def test_the_runner_of_a_device_is_signed_for_the_team_that_signed_the_app(self):
        description = "Executable=/build/App.app/App\nAuthority=Apple Development: Someone (ABCDE12345)\nTeamIdentifier=FGHIJ67890\n"
        assert AppleUiTests.team(description) == "FGHIJ67890"
        assert AppleUiRunner.signing("FGHIJ67890") == ["-allowProvisioningUpdates", "DEVELOPMENT_TEAM=FGHIJ67890", "CODE_SIGN_STYLE=Automatic", "CODE_SIGN_IDENTITY=Apple Development"]
        with pytest.raises(BuildError, match="carries no signature of a development team"):
            AppleUiTests.team("Executable=/build/App.app/App\nSignature=adhoc\nTeamIdentifier=not set\n")

    def test_the_runner_of_each_app_takes_the_identifier_of_the_app_so_two_apps_never_replace_each_other(self):
        assert AppleUiRunner.runner("com.haylen.app.rides") == "com.haylen.app.rides.uitests.xctrunner"
        assert AppleUiRunner.runner("com.haylen.app.music") == "com.haylen.app.music.uitests.xctrunner"

    @staticmethod
    def stop_simulator(run: UiTestRun, stopped: dict[str, bool], command: list, environment: dict[str, str]) -> list[str]:
        """Fails the run of the tests as xcodebuild does once the simulator shut down under it."""
        stopped["now"] = True
        raise BuildError("The UI tests failed.")

    @staticmethod
    def run_until_stopped(stopped: dict[str, bool], recorded: RecordedCommands, command: list, **options: object) -> None:
        """Records a command, which fails on a simulator that shut down."""
        recorded.run(command, **options)
        if stopped:
            AppleUiTestsTest.fail(command)

    def test_a_simulator_that_shuts_down_during_the_tests_hides_neither_their_failure_nor_the_cleanup(self, tmp_path, monkeypatch):
        stopped: dict[str, bool] = {}
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch, stopped=stopped)
        monkeypatch.setattr("haylen.platforms.apple.apple_ui_tests.UnifiedLog", AppleUiTestsTest.SilentLog)
        monkeypatch.setattr(UiTestRun, "run", functools.partialmethod(AppleUiTestsTest.stop_simulator, stopped))
        monkeypatch.setattr(recorded.context.process, "attempt", functools.partial(AppleUiTestsTest.record_tool, recorded))
        monkeypatch.setattr(recorded.context.process, "run", functools.partial(AppleUiTestsTest.run_until_stopped, stopped, recorded))
        app = tmp_path / "Tests.app"
        app.mkdir()
        (app / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "com.haylen.app.tests", "CFBundleExecutable": "Tests"}))
        product = types.SimpleNamespace(path=app, prepared=types.SimpleNamespace(product=types.SimpleNamespace(app=types.SimpleNamespace(platforms={}))))
        (tmp_path / "runner").mkdir()
        with pytest.raises(BuildError, match=r"The UI tests failed\."):
            AppleUiTests(recorded.context).run_on_simulator(product, "ios-simulator", "PHONE", tmp_path / "runner", tmp_path / "screenshots", [])
        removed = [command[4] for command in recorded.commands if command[2:3] == ["uninstall"]]
        assert removed == ["com.haylen.app.tests", AppleUiRunner.runner("com.haylen.app.tests")]

    def test_the_ios_simulator_run_gives_the_keyboard_minimization_back_the_value_it_had(self):
        assert [AppleUiTests.keyboard_command("UDID", value)[4:] for value in (False, True, None)] == [
            ["defaults", "write", AppleUiTests.KEYBOARD_DOMAIN, AppleUiTests.KEYBOARD_MINIMIZATION, "-bool", "NO"],
            ["defaults", "write", AppleUiTests.KEYBOARD_DOMAIN, AppleUiTests.KEYBOARD_MINIMIZATION, "-bool", "YES"],
            ["defaults", "delete", AppleUiTests.KEYBOARD_DOMAIN, AppleUiTests.KEYBOARD_MINIMIZATION],
        ]

    def test_the_unified_log_keeps_the_errors_it_relays_by_the_level_of_their_record(self):
        started = "[2026-11-19 10:00:00.000] [info] Started."
        silent = "[2026-11-19 10:00:00.100] [warning] The audio output does not answer, so the app runs without sound until the system opens it."
        parted = "[2026-11-19 10:00:00.200] [error] The view parted."
        # The unified log gives a warning of the engine the type of an error, so only the level of the record tells them apart.
        events = [
            json.dumps({"messageType": "Info", "eventMessage": started}),
            json.dumps({"messageType": "Error", "eventMessage": silent}),
            json.dumps({"messageType": "Error", "eventMessage": parted}),
            json.dumps({"messageType": "Info", "eventMessage": "[error] printed by a script"}),
            "Filtering the log data.",
        ]
        errors: list[str] = []
        stdout, stderr = io.StringIO(), io.StringIO()
        UnifiedLog.relay(iter(line + "\n" for line in events), errors, Terminal(stdout, stderr, {}, Path("test.log")))
        assert errors == [parted]
        assert stderr.getvalue() == f"{silent}\n{parted}\n"
        assert stdout.getvalue() == f"{started}\n[error] printed by a script\nFiltering the log data.\n"

    @staticmethod
    def unbuilt(architectures: tuple[str, ...] | None) -> None:
        pytest.fail("The run built the app before it checked the request.")

    def test_a_request_that_the_run_cannot_serve_stops_it_before_anything_builds(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        tests = AppleUiTests(RecordedCommands(tmp_path).context)
        product = ProductRequest(tmp_path, "macos", Configuration.DEBUG, Configuration.RELEASE, None)
        with pytest.raises(UnsupportedTargetError, match='Device Farm runs the UI tests of "android" and "ios"'):
            tests.run(UiTestRequest(product, None, ("iPhone 17",), ()), AppleUiTestsTest.unbuilt)
        with pytest.raises(UnsupportedTargetError, match='run on this Mac, so they take no "--device"'):
            tests.run(UiTestRequest(product, "PHONE", (), ()), AppleUiTestsTest.unbuilt)
        with pytest.raises(InvalidManifestError, match=re.escape('has no UI tests for "apple". Write them in Swift')):
            tests.run(UiTestRequest(product, None, (), ()), AppleUiTestsTest.unbuilt)

    @staticmethod
    def paired(command: list) -> str:
        """Answers the lists of simctl for an iPhone simulator and the watch simulator of its active pair, both booted."""
        if command[:4] == ["xcrun", "simctl", "list", "pairs"]:
            pair = {"watch": {"udid": "WATCH", "name": "Apple Watch Series 11", "state": "Booted"}, "phone": {"udid": "PHONE"}, "state": "(active, connected)"}
            return json.dumps({"pairs": {"P": pair}})
        phone = {"udid": "PHONE", "name": "iPhone 18 Pro", "state": "Booted", "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-18-Pro"}
        watch = {"udid": "WATCH", "name": "Apple Watch Series 11", "state": "Booted"}
        return json.dumps({"devices": {"com.apple.CoreSimulator.SimRuntime.iOS-27-2": [phone], "com.apple.CoreSimulator.SimRuntime.watchOS-27-2": [watch]}})

    def test_a_build_without_a_watch_app_leaves_the_tests_of_the_watch_out_unless_the_run_names_them(self, tmp_path):
        """A build profile may bring the watch app, so a build without it runs the tests of the phone and says which ones it left out, on the Apple TV and the Vision Pro too, while a run that names a class of the watch stops."""
        for platform in AppleUiTests.PLATFORMS:
            AppleUiTests.require_watch_app(platform, None, ())
        AppleUiTests.require_watch_app("ios-simulator", tmp_path / "Tests Watch.app", ("WatchMessageTests",))
        with pytest.raises(InvalidManifestError, match=r'"WatchMessageTests" drive the watch app.*"--profile"'):
            AppleUiTests.require_watch_app("ios-simulator", None, ("WatchMessageTests",))

        assert "embeds no watch app" in AppleUiTests.left_out_watch_tests("ios-simulator", tmp_path)
        assert '"--target ios-simulator"' in AppleUiTests.left_out_watch_tests("tvos-simulator", tmp_path)

    def test_the_watch_app_of_a_companion_runs_its_tests_on_the_watch_simulator_paired_with_the_iphone_simulator(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "engine")
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        monkeypatch.setattr(XcodeGen, "path", staticmethod(lambda context: Path("/tools/xcodegen")))
        recorded = RecordedCommands(tmp_path, answer=AppleUiTestsTest.paired)
        monkeypatch.setattr(UiTestRun, "run", functools.partialmethod(AppleUiTestsTest.record_tests, recorded))
        monkeypatch.setattr(recorded.context.process, "attempt", functools.partial(AppleUiTestsTest.record_tool, recorded))
        app = tmp_path / "Tests.app"
        watch_app = app / "Watch" / "Tests Watch.app"
        watch_app.mkdir(parents=True)
        (app / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "com.haylen.app.tests"}))
        (watch_app / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "com.haylen.app.tests.watchkitapp"}))
        manifest = types.SimpleNamespace(platforms={}, folder=tmp_path / "app")
        product = types.SimpleNamespace(path=app, prepared=types.SimpleNamespace(product=types.SimpleNamespace(app=manifest)))

        watch = AppleUiTests(recorded.context).run_watch_on_simulator(product, watch_app, None, None, tmp_path / "ui-tests" / "watchos", ["WatchMessageTests"])

        assert watch == "Apple Watch Series 11"
        build = next(command for command in recorded.commands if command[:2] == ["xcodebuild", "build-for-testing"])
        assert build[build.index("-scheme") + 1 : build.index("-destination") + 2] == ["watchOS", "-destination", "id=WATCH"]
        installs = [command[3:] for command in recorded.commands if command[2:3] == ["install"]]
        assert installs == [["PHONE", str(app)], ["WATCH", str(watch_app)]]
        tests = next(command for command in recorded.commands if command[:2] == ["xcodebuild", "test-without-building"])
        assert "-only-testing:watchOS/WatchMessageTests" in tests
        uninstalled = [command[3:] for command in recorded.commands if command[2:3] == ["uninstall"]]
        assert uninstalled == [["PHONE", "com.haylen.app.tests"], ["WATCH", "com.haylen.app.tests.watchkitapp"], ["WATCH", "com.haylen.app.tests.watchkitapp.uitests.xctrunner"]]
