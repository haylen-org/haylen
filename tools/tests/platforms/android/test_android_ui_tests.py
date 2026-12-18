import functools
import io
import re
import sys
import tarfile
from pathlib import Path

import pytest

from haylen.core.clock import Clock
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.process import Process
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.model.ui_test_request import UiTestRequest
from haylen.platforms.android.android_ui_tests import AndroidUiTests
from tests.support.recorded_commands import RecordedCommands


class AndroidUiTestsTest:
    """The Android runner runs its instrumentation against the app, the classes that the run names alone, under a package that names the app, turns the emulator when a test asks, copies the screenshots from the files of the current user of the device, gives every setting it changed its value back, and stops before anything builds when the app has no Kotlin tests."""

    def test_the_android_runner_builds_with_the_tests_and_the_identifier_of_the_app_and_instruments_itself(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        command = [str(part) for part in AndroidUiTests(recorded.context).gradle(Path("/app/ui-tests/android"), "com.haylen.app.tests", Path("/build/android-ui-tests"))]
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
            entry.size = len(AndroidUiTestsTest.PICTURE)
            files.addfile(entry, io.BytesIO(AndroidUiTestsTest.PICTURE))
        return Process.Answer(0, archive.getvalue(), b"")

    def test_the_android_run_copies_the_screenshots_from_the_files_of_the_current_user(self, tmp_path, monkeypatch):
        ran: list[list[str]] = []
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")}, lambda command: "10\n" if command[-1] == "get-current-user" else "")
        monkeypatch.setattr(recorded.context.process, "attempt", functools.partial(AndroidUiTestsTest.runner_files, ran))
        output = tmp_path / "screenshots"
        output.mkdir()
        AndroidUiTests(recorded.context).copy_results("SERIAL", "com.haylen.app.tests", output)
        assert [command[3:8] for command in ran] == [["shell", "run-as", "com.haylen.app.tests.test", "--user", "10"], ["exec-out", "run-as", "com.haylen.app.tests.test", "--user", "10"]]
        assert (output / "car-display.png").read_bytes() == AndroidUiTestsTest.PICTURE

    def test_the_android_run_passes_only_when_the_instrumentation_ended_and_no_test_failed(self):
        passed = ["INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_STATUS_CODE: 0", "INSTRUMENTATION_RESULT: stream=", "OK (1 test)", "INSTRUMENTATION_CODE: -1"]
        assert AndroidUiTests.passed(passed)
        assert not AndroidUiTests.passed(["INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_STATUS_CODE: -2", "INSTRUMENTATION_CODE: -1"])
        assert not AndroidUiTests.passed(["INSTRUMENTATION_STATUS: test=testA", "INSTRUMENTATION_RESULT: shortMsg=Process crashed."])

    def test_the_android_run_gives_each_secure_setting_back_the_value_it_had(self, tmp_path):
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        (tmp_path / "sdk" / "platform-tools" / "adb").write_text("", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")})
        tests = AndroidUiTests(recorded.context)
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
        tests = AndroidUiTests(recorded.context)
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
        adb.write_text(f"#!{sys.executable}\n{AndroidUiTestsTest.CONSOLE_ACCELERATION}\n", encoding="utf-8")
        adb.chmod(0o755)
        output = io.StringIO()
        terminal = Terminal(output, output, {}, tmp_path / "logs" / "test.log")
        context = ToolingContext(terminal, Process(terminal), Clock(), 1, {"ANDROID_HOME": str(tmp_path / "sdk")})
        assert AndroidUiTests(context).acceleration("emulator-5554") == "0:9.77631:0.812349"

    def test_the_android_run_leaves_the_accelerometer_alone_while_no_test_turns_the_emulator(self, tmp_path):
        (tmp_path / "sdk" / "platform-tools").mkdir(parents=True)
        (tmp_path / "sdk" / "platform-tools" / "adb").write_text("", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "sdk")}, lambda command: "KO: unknown sensor name\n")
        tests = AndroidUiTests(recorded.context)
        tests.answer("emulator-5554", "INSTRUMENTATION_STATUS: test=testA")
        tests.restore_acceleration("emulator-5554")
        assert recorded.commands == []

    def test_the_runner_of_each_app_takes_the_identifier_of_the_app_so_two_apps_never_replace_each_other(self):
        assert AndroidUiTests.runner("com.haylen.app.rides") == "com.haylen.app.rides.test"
        assert AndroidUiTests.runner("com.haylen.app.music") == "com.haylen.app.music.test"
        runner = (AndroidUiTests.PROJECT / "runner" / "build.gradle.kts").read_text(encoding="utf-8")
        assert f'testApplicationId = "$app{AndroidUiTests.RUNNER_SUFFIX}"' in runner

    def test_an_app_without_kotlin_tests_stops_the_run_before_anything_builds(self, tmp_path):
        product = ProductRequest(tmp_path, "android", Configuration.DEBUG, Configuration.RELEASE, None)
        tests = AndroidUiTests(RecordedCommands(tmp_path).context)
        with pytest.raises(InvalidManifestError, match=re.escape('has no UI tests for "android". Write them in Kotlin')):
            tests.run(UiTestRequest(product, None, (), ()), lambda architectures: pytest.fail("The run built the app before it found its tests."))
