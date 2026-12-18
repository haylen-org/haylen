import datetime
import functools
import io
import json
import plistlib
import re
import sys
import tarfile
import types
from pathlib import Path

import pytest

from haylen.core.clock import Clock
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.process import Process
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_ui_tests import AndroidUiTests
from haylen.engine.mac_keyboard import MacKeyboard
from haylen.engine.ui_test_results import UiTestResults
from haylen.engine.ui_test_run import UiTestRun
from haylen.engine.ui_tests import UiTests
from haylen.engine.windows_ui_tests import WindowsUiTests
from haylen.platforms.apple.unified_log import UnifiedLog
from tests.support.phone_simulator import PhoneSimulator
from tests.support.recorded_commands import RecordedCommands


class UiTestsTest:
    """The UI tests run the scheme of their platform on one simulator or device with the identifier of the app, or on this Mac with the bundle of the app, the runner of a device carries the signature of the team of the app, the Android runner runs its instrumentation against the app, the Windows runner runs pytest on the Python tests of the app, both run the classes that the run names alone, the Android run turns the emulator when a test asks and copies the screenshots from the files of the current user of the device, the Android run and an iOS simulator run give every setting they changed its value back, each runner takes the tests of its own folder, a simulator run fails on the errors that the engine logs meanwhile, a failed run keeps its results in a folder of its own, and a failure on a simulator samples the app."""

    def test_the_runner_runs_the_scheme_of_the_platform_and_its_info_names_the_app(self):
        project = (Path("/build/HaylenUITests.xcodeproj"), "visionOS", "id=SIMULATOR-ID", Path("/build/derived"))
        common = ["-project", "/build/HaylenUITests.xcodeproj", "-scheme", "visionOS", "-destination", "id=SIMULATOR-ID", "-derivedDataPath", "/build/derived"]
        assert [str(part) for part in UiTests.command("build-for-testing", *project)] == ["xcodebuild", "build-for-testing", *common]
        limits = ["-test-timeouts-enabled", "YES", "-maximum-test-execution-time-allowance", "600", "-collect-test-diagnostics", "never"]
        assert [str(part) for part in UiTests.command("test-without-building", *project)] == ["xcodebuild", "test-without-building", *common, *limits]
        only = ["-only-testing:visionOS/MenuTests", "-only-testing:visionOS/CameraTests"]
        assert [str(part) for part in UiTests.command("test-without-building", *project, ["MenuTests", "CameraTests"])] == ["xcodebuild", "test-without-building", *common, *limits, *only]
        env = UiTests.generation({"HOME": "/Users/me"}, Path("/app/ui-tests/apple"), Path("/build/runner"), "com.haylen.app.tests", "/build/screenshots")
        assert env == {
            "HOME": "/Users/me",
            "HAYLEN_UI_TESTS": "/app/ui-tests/apple",
            "HAYLEN_UI_RUNNER": "/build/runner",
            "HAYLEN_UI_BUNDLE": "com.haylen.app.tests.uitests",
            "HAYLEN_UI_APP": "com.haylen.app.tests",
            "HAYLEN_UI_APP_PATH": "",
            "HAYLEN_UI_OUTPUT": "/build/screenshots",
            "HAYLEN_UI_INPUT_SOURCE": "",
        }
        mac = UiTests.generation({}, Path("/app/ui-tests/apple"), Path("/build/runner"), "com.haylen.app.tests", "/build/screenshots", Path("/build/products/Tests.app"))
        assert mac["HAYLEN_UI_APP_PATH"] == "/build/products/Tests.app"
        assert mac["HAYLEN_UI_INPUT_SOURCE"] == str(Path("/build/runner/input-source"))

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
        # A runner of CI shut down the simulator that the run booted while the runner built for minutes, so the app found it off.
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch)
        monkeypatch.setattr("haylen.engine.ui_tests.UnifiedLog", UiTestsTest.SilentLog)
        monkeypatch.setattr(UiTestRun, "run", functools.partialmethod(UiTestsTest.record_tests, recorded))
        monkeypatch.setattr(recorded.context.process, "attempt", functools.partial(UiTestsTest.record_tool, recorded))
        app = tmp_path / "Tests.app"
        app.mkdir()
        (app / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "com.haylen.app.tests", "CFBundleExecutable": "Tests"}))
        product = types.SimpleNamespace(path=app, prepared=types.SimpleNamespace(product=types.SimpleNamespace(app=types.SimpleNamespace(platforms={}))))
        name = UiTests(recorded.context, None).run_on_simulator(product, "ios-simulator", "PHONE", tmp_path / "runner", tmp_path / "screenshots", [])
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
        command = UiTests.command("test-without-building", *project, ["MacTextInputTests"], Path("/build/results/macos/tests.xcresult"))
        assert [str(part) for part in command[-2:]] == ["-resultBundlePath", "/build/results/macos/tests.xcresult"]
        assert UiTests.attachment_name("mac-text-typed_0_F94D26F7-1A0F-4684-8E9F-28323BDE0082.png") == "mac-text-typed.png"
        assert UiTests.attachment_name("Screenshot at failure.png") is None
        assert UiTests.attachment_name("Debug description for `Any (First Match)`_0_673AA5DB-655A-4A79-AA1E-C275192DDF41.txt") is None
        assert UiTests.attachment_name("App UI hierarchy for com.haylen_0_7E4CC8AB-4832-4597-9ADE-9504291B7D70.tests") is None
        spec = (UiTests.PROJECT / "project.yml").read_text(encoding="utf-8")
        mac = spec[spec.index("  macOS:\n    type: bundle.ui-testing") : spec.index("schemes:")]
        assert "HaylenUIOutput" not in mac

        recorded = RecordedCommands(tmp_path)
        attachments = tmp_path / "attachments"
        output = tmp_path / "screenshots"
        output.mkdir()
        recorded.context.process.run = functools.partial(UiTestsTest.export, recorded, attachments)
        UiTests(recorded.context, None).export_screenshots(tmp_path / "macos.xcresult", attachments, output)
        assert [path.name for path in output.iterdir()] == ["mac-text-typed.png"]
        assert (output / "mac-text-typed.png").read_bytes() == b"typed"
        assert not attachments.exists()
        assert recorded.commands == [["xcrun", "xcresulttool", "export", "attachments", "--path", str(tmp_path / "macos.xcresult"), "--output-path", str(attachments)]]

    def test_a_failed_export_after_failed_mac_tests_only_warns_so_the_failure_of_the_tests_stays(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        results = tmp_path / "macos.xcresult"
        results.mkdir()
        recorded.context.process.run = UiTestsTest.fail
        UiTests(recorded.context, None).clean_up_failed_mac_run(MacKeyboard(tmp_path / "input-source", Clock()), results, tmp_path / "attachments", tmp_path)
        assert "could not be exported" in recorded.output.getvalue()
        UiTests(recorded.context, None).clean_up_failed_mac_run(MacKeyboard(tmp_path / "input-source", Clock()), tmp_path / "missing.xcresult", tmp_path / "attachments", tmp_path)

    def test_a_failed_run_keeps_its_results_in_a_folder_of_its_own_that_names_the_device_and_the_tests(self, tmp_path):
        # A run that failed lost its result bundle and the log of its simulator to the runs that came after it, so the cause of a stop of the app at its start could not be read.
        started = datetime.datetime(2026, 11, 27, 3, 4, 5)
        results = UiTestResults(tmp_path, "tvos-simulator", "Apple TV 4K (3rd generation)", ["RemoteTextInputTests"], started)
        assert results.folder == tmp_path / "results" / "2026-11-27-03-04-05-apple-tv-4k-3rd-generation"
        assert results.bundle == results.folder / "tests.xcresult"
        command = UiTests.command("test-without-building", Path("/runner.xcodeproj"), "tvOS", "id=TV", Path("/derived"), ["RemoteTextInputTests"], results.bundle)
        assert [str(part) for part in command[-2:]] == ["-resultBundlePath", str(results.bundle)]
        failure = "/tests/HaylenUITestCase.swift:83: error: -[HaylenUITests.RemoteTextInputTests testTheKeyboardOfTheSystemTypesIntoTheSearch] : Failed to get matching snapshots: Timed out while evaluating UI query."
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
        assert UiTests.app_process(listing, "com.haylen.app.tests") == 977
        assert UiTests.app_process(listing, "com.haylen.app.other") is None
        assert UiTests.app_process(listing, "com.haylen") is None
        recorded = RecordedCommands(tmp_path, answer=lambda command: listing)
        UiTests(recorded.context, None).sample_app("TV", "com.haylen.app.tests", tmp_path / "run")
        assert recorded.commands == [["xcrun", "simctl", "spawn", "TV", "launchctl", "list"], ["sample", "977", "3", "-file", str(tmp_path / "run" / "sample-1.txt")]]

    def test_the_runner_of_a_device_is_signed_for_the_team_that_signed_the_app(self):
        description = "Executable=/build/App.app/App\nAuthority=Apple Development: Someone (ABCDE12345)\nTeamIdentifier=FGHIJ67890\n"
        assert UiTests.team(description) == "FGHIJ67890"
        assert UiTests.signing("FGHIJ67890") == ["-allowProvisioningUpdates", "DEVELOPMENT_TEAM=FGHIJ67890", "CODE_SIGN_STYLE=Automatic", "CODE_SIGN_IDENTITY=Apple Development"]
        with pytest.raises(BuildError, match="carries no signature of a development team"):
            UiTests.team("Executable=/build/App.app/App\nSignature=adhoc\nTeamIdentifier=not set\n")

    def test_the_runner_builds_for_ios_tvos_visionos_and_the_mac_with_the_tests_of_the_app(self):
        spec = (UiTests.PROJECT / "project.yml").read_text(encoding="utf-8")
        for scheme in (*(scheme for scheme, _ in UiTests.PLATFORMS.values()), UiTests.MAC_SCHEME):
            assert f"  {scheme}:\n    type: bundle.ui-testing" in spec
        assert "HaylenUIAppPath: ${HAYLEN_UI_APP_PATH}" in spec
        assert UiTests.mac_destination().startswith("platform=macOS,arch=")
        assert set(UiTests.DEVICES.values()) == {scheme for scheme, _ in UiTests.PLATFORMS.values()}
        assert "path: ${HAYLEN_UI_TESTS}" in spec
        for variable in ("HAYLEN_UI_RUNNER", "HAYLEN_UI_APP", "HAYLEN_UI_OUTPUT", "HAYLEN_UI_INPUT_SOURCE"):
            assert f"${{{variable}}}" in spec
        assert "PRODUCT_BUNDLE_IDENTIFIER: ${HAYLEN_UI_BUNDLE}" in spec

    def test_the_runner_of_each_app_takes_the_identifier_of_the_app_so_two_apps_never_replace_each_other(self):
        assert UiTests.runner("com.haylen.app.rides") == "com.haylen.app.rides.uitests.xctrunner"
        assert UiTests.runner("com.haylen.app.music") == "com.haylen.app.music.uitests.xctrunner"
        assert AndroidUiTests.runner("com.haylen.app.rides") == "com.haylen.app.rides.test"
        assert AndroidUiTests.runner("com.haylen.app.music") == "com.haylen.app.music.test"
        runner = (AndroidUiTests.PROJECT / "runner" / "build.gradle.kts").read_text(encoding="utf-8")
        assert f'testApplicationId = "$app{AndroidUiTests.RUNNER_SUFFIX}"' in runner

    def test_the_ui_tests_take_an_apple_or_android_platform_and_an_app_with_tests_of_its_runner(self, tmp_path):
        tests = UiTests(RecordedCommands(tmp_path).context, None)
        with pytest.raises(UnsupportedTargetError, match='"ios-simulator", "tvos-simulator", "visionos-simulator", "ios", "tvos", "visionos", "macos", "catalyst", "android", "windows"'):
            tests.run(str(tmp_path), "web", "Debug", None)
        with pytest.raises(UnsupportedTargetError, match='so "--device-farm" takes no "--ui-test"'):
            tests.run(str(tmp_path), "ios", "Debug", None, ["Google Pixel 9"], ["CameraTests"])
        (tmp_path / "haylen.json").write_text("{}", encoding="utf-8")
        with pytest.raises(InvalidManifestError, match=re.escape('has no UI tests for "apple". Write them in Swift')):
            UiTests.tests(str(tmp_path), "apple")
        (tmp_path / "ui-tests" / "apple").mkdir(parents=True)
        (tmp_path / "ui-tests" / "apple" / "AppTests.swift").write_text("", encoding="utf-8")
        assert UiTests.tests(str(tmp_path), "apple") == (tmp_path.resolve(), tmp_path.resolve() / "ui-tests" / "apple")
        with pytest.raises(InvalidManifestError, match=re.escape('has no UI tests for "android". Write them in Kotlin')):
            UiTests.tests(str(tmp_path), "android")

    def test_the_android_runner_builds_with_the_tests_and_the_identifier_of_the_app_and_instruments_itself(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        command = [str(part) for part in AndroidUiTests(recorded.context, None).gradle(Path("/app/ui-tests/android"), "com.haylen.app.tests", Path("/build/android-ui-tests"))]
        assert command[1:4] == ["-p", str(AndroidUiTests.PROJECT), ":runner:assembleDebug"]
        assert command[-3:] == ["-PhaylenUiTests=/app/ui-tests/android", "-PhaylenUiApp=com.haylen.app.tests", "-PhaylenBuildDirectory=/build/android-ui-tests"]
        assert AndroidUiTests.instrument("com.haylen.app.tests") == ["am", "instrument", "-w", "-r", "com.haylen.app.tests.test/androidx.test.runner.AndroidJUnitRunner"]
        classes = ["-e", "class", "com.haylen.app.uitests.DeviceTests,com.haylen.app.uitests.PermissionTests"]
        assert AndroidUiTests.instrument("com.haylen.app.tests", ["DeviceTests", "PermissionTests"]) == [
            "am",
            "instrument",
            "-w",
            "-r",
            *classes,
            "com.haylen.app.tests.test/androidx.test.runner.AndroidJUnitRunner",
        ]
        runner = (AndroidUiTests.PROJECT / "runner" / "build.gradle.kts").read_text(encoding="utf-8")
        assert 'experimentalProperties["android.experimental.self-instrumenting"] = true' in runner
        manifest = (AndroidUiTests.PROJECT / "runner" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert 'android:value="${haylenUiApp}"' in manifest

    PICTURE = b"The bytes of a screenshot."
    # What the console of the Android emulator answers to "adb emu sensor get acceleration", whose lines end with a carriage return and a line feed.
    CONSOLE_ACCELERATION = 'import sys; sys.stdout.buffer.write(b"acceleration = 0:9.77631:0.812349\\r\\nOK\\r\\n")'

    @staticmethod
    def runner_files(ran: list[list[str]], command: list, **_: object) -> Process.Answer:
        """Answers adb for a device whose runner saved one screenshot, which the archive of its folder holds."""
        ran.append([str(part) for part in command])
        archive = io.BytesIO()
        with tarfile.open(fileobj=archive, mode="w") as files:
            entry = tarfile.TarInfo("ui-tests/car-display.png")
            entry.size = len(UiTestsTest.PICTURE)
            files.addfile(entry, io.BytesIO(UiTestsTest.PICTURE))
        return Process.Answer(0, archive.getvalue(), b"")

    def test_the_android_run_copies_the_screenshots_from_the_files_of_the_current_user(self, tmp_path, monkeypatch):
        ran: list[list[str]] = []
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")}, lambda command: "10\n" if command[-1] == "get-current-user" else "")
        monkeypatch.setattr(recorded.context.process, "attempt", functools.partial(UiTestsTest.runner_files, ran))
        output = tmp_path / "screenshots"
        output.mkdir()
        AndroidUiTests(recorded.context, None).copy_results("SERIAL", "com.haylen.app.tests", output)
        assert [command[3:8] for command in ran] == [["shell", "run-as", "com.haylen.app.tests.test", "--user", "10"], ["exec-out", "run-as", "com.haylen.app.tests.test", "--user", "10"]]
        assert (output / "car-display.png").read_bytes() == UiTestsTest.PICTURE

    def test_the_android_run_passes_only_when_the_instrumentation_ended_and_no_test_failed(self):
        passed = ["INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_STATUS_CODE: 0", "INSTRUMENTATION_RESULT: stream=", "OK (1 test)", "INSTRUMENTATION_CODE: -1"]
        assert AndroidUiTests.passed(passed)
        assert not AndroidUiTests.passed(["INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_STATUS_CODE: -2", "INSTRUMENTATION_CODE: -1"])
        assert not AndroidUiTests.passed(["INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_RESULT: shortMsg=Process crashed."])

    def test_the_android_run_gives_each_secure_setting_back_the_value_it_had(self, tmp_path):
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        (tmp_path / "sdk" / "platform-tools" / "adb").write_text("", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")})
        tests = AndroidUiTests(recorded.context, None)
        for value in ("confirmed", "", None):
            tests.restore_setting("SERIAL", "immersive_mode_confirmations", value)
        assert [command[-5:] for command in recorded.commands] == [
            ["settings", "put", "secure", "immersive_mode_confirmations", "confirmed"],
            ["settings", "put", "secure", "immersive_mode_confirmations", "''"],
            ["shell", "settings", "delete", "secure", "immersive_mode_confirmations"],
        ]

    def test_the_android_run_turns_the_emulator_when_a_test_asks_and_reads_its_accelerometer(self, tmp_path):
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        (tmp_path / "sdk" / "platform-tools" / "adb").write_text("", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")}, lambda command: "acceleration = 0:9.77631:0.812349\nOK\n")
        tests = AndroidUiTests(recorded.context, None)
        for line in ("INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_STATUS: haylenTurn=3", "INSTRUMENTATION_STATUS: haylenTurn=0\r"):
            tests.answer("emulator-5554", line)
        tests.restore_acceleration("emulator-5554")
        assert [command[-5:] for command in recorded.commands] == [
            ["emulator-5554", "emu", "sensor", "get", "acceleration"],
            ["emu", "sensor", "set", "acceleration", "-9.80665:0:0"],
            ["emu", "sensor", "set", "acceleration", "0:9.80665:0"],
            ["emu", "sensor", "set", "acceleration", "0:9.77631:0.812349"],
        ]
        assert AndroidUiTests.is_emulator("emulator-5554")
        assert not AndroidUiTests.is_emulator("0061296928")

    def test_the_android_run_reads_the_accelerometer_from_the_lines_of_the_emulator_console(self, tmp_path):
        tools = tmp_path / "sdk" / "platform-tools"
        tools.mkdir(parents=True)
        adb = tools / "adb"
        adb.write_text(f"#!{sys.executable}\n{UiTestsTest.CONSOLE_ACCELERATION}\n", encoding="utf-8")
        adb.chmod(0o755)
        output = io.StringIO()
        terminal = Terminal(output, output, {}, tmp_path / "logs" / "test.log")
        context = ToolingContext(terminal, Process(terminal), Clock(), 1, {"ANDROID_HOME": str(tmp_path / "sdk")})
        assert AndroidUiTests(context, None).acceleration("emulator-5554") == "0:9.77631:0.812349"

    def test_the_android_run_leaves_the_accelerometer_alone_while_no_test_turns_the_emulator(self, tmp_path):
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        (tmp_path / "sdk" / "platform-tools" / "adb").write_text("", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")}, lambda command: "KO: unknown sensor name\n")
        tests = AndroidUiTests(recorded.context, None)
        tests.answer("emulator-5554", "INSTRUMENTATION_STATUS: test=testA")
        tests.restore_acceleration("emulator-5554")
        assert recorded.commands == []

    def test_the_ios_simulator_run_gives_the_keyboard_minimization_back_the_value_it_had(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        tests = UiTests(recorded.context, None)
        for value in (False, True, None):
            tests.set_keyboard_minimization("UDID", value)
        assert [command[4:] for command in recorded.commands] == [
            ["defaults", "write", UiTests.KEYBOARD_DOMAIN, UiTests.KEYBOARD_MINIMIZATION, "-bool", "NO"],
            ["defaults", "write", UiTests.KEYBOARD_DOMAIN, UiTests.KEYBOARD_MINIMIZATION, "-bool", "YES"],
            ["defaults", "delete", UiTests.KEYBOARD_DOMAIN, UiTests.KEYBOARD_MINIMIZATION],
        ]

    def test_the_windows_run_runs_pytest_on_the_tests_of_the_app_with_the_settings_of_the_runner(self, tmp_path):
        command = WindowsUiTests.command(Path("/app/ui-tests/windows"), ["TextInputTests", "MenuTests"])
        assert command[1:4] == ["-m", "pytest", str(Path("/app/ui-tests/windows"))]
        assert command[command.index("-c") + 1] == str(WindowsUiTests.SUPPORT / "pytest.ini")
        assert command[-2:] == ["-k", "TextInputTests or MenuTests"]
        assert "-k" not in WindowsUiTests.command(Path("/app/ui-tests/windows"))
        environment = WindowsUiTests.environment({"PATH": "/bin"}, Path("/products/tests.exe"), Path("/screenshots"))
        assert environment == {"PATH": "/bin", "HAYLEN_UI_APP": str(Path("/products/tests.exe")), "HAYLEN_UI_OUTPUT": str(Path("/screenshots")), "PYTHONPATH": str(WindowsUiTests.SUPPORT)}
        assert (WindowsUiTests.SUPPORT / "haylen_ui_test_case.py").is_file()
        assert WindowsUiTests.STARTED.search("collected 5 items")
        (tmp_path / "haylen.json").write_text("{}", encoding="utf-8")
        (tmp_path / "ui-tests" / "windows").mkdir(parents=True)
        (tmp_path / "ui-tests" / "windows" / "test_menu.py").write_text("", encoding="utf-8")
        assert UiTests.tests(str(tmp_path), "windows") == (tmp_path.resolve(), tmp_path.resolve() / "ui-tests" / "windows")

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
