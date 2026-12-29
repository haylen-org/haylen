import functools
import os
import shlex
import subprocess
import tarfile
import time
from pathlib import Path
from typing import BinaryIO

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.engine.android_gpu_tests import AndroidGpuTests
from haylen.engine.android_test_device import AndroidTestDevice
from haylen.engine.suite_shard import SuiteShard
from haylen.toolchains.android_sdk import AndroidSdk
from tests.support.recorded_commands import RecordedCommands


class AndroidGpuTestsTest:
    """The GPU tests of Android build alone for the ABI of the device as the library of a test app, which replaces the copy that an earlier run left on the device, starts with the variables of the tests and leaves results that the run copies back only when it wrote them, an emulator that ends while the run uses it leaves its output and its crash dumps where the run names them, and a run that fails while the emulator answers keeps the records of the system about apps that stopped responding or crashed."""

    class DyingEmulator:
        """An emulator process that writes the line that names the folder of its crash dumps into its output, as the emulator does as it starts, and that ends when a test says so, or the stream of the log of the device, which writes a line of the device."""

        crashes = Path()
        started = False
        answering = True
        DEVICE_LINE = "12-10 08:00:00.000  512  512 W Watchdog: the last line of the device"

        def __init__(self, command: list[str], stdout: BinaryIO, **options: object) -> None:
            self.command = command
            self.ended: int | None = None
            if "logcat" in command:
                stdout.write(f"{AndroidGpuTestsTest.DyingEmulator.DEVICE_LINE}\n".encode())
                return
            AndroidGpuTestsTest.DyingEmulator.started = True
            stdout.write(f"INFO | Storing crashdata in: {AndroidGpuTestsTest.DyingEmulator.crashes}, detection is enabled for process: 1\n".encode())

        def terminate(self) -> None:
            self.ended = 0

        def poll(self) -> int | None:
            return self.ended

        def wait(self, timeout: float | None = None) -> int:
            return 0

        def kill(self) -> None:
            self.ended = -9

    @staticmethod
    def sdk(tmp_path: Path) -> Path:
        sdk = tmp_path / "sdk"
        (sdk / "ndk" / "30.0.16248370").mkdir(parents=True)
        (sdk / "platform-tools").mkdir()
        return sdk

    def test_the_app_starts_with_the_variables_of_the_tests_alone_and_escapes_their_commas(self, tmp_path):
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))})
        tests = AndroidGpuTests(recorded.context)
        environment = {"GTEST_FILTER": "GpuBlendTest.*:Gpu*Test.Draws*", "GTEST_PROBE": "a,b", "HAYLEN_R2_SECRET": "secret", "HOME": "/home/me"}
        command = [str(part) for part in tests.launch_command("SERIAL", "vulkan", environment)]
        assert command[1:10] == ["-s", "SERIAL", "shell", "am", "start", "-S", "-W", "-n", f"{AndroidGpuTests.APP}/android.app.NativeActivity"]
        assert command[10:12] == ["--esa", "environment"]
        assert shlex.split(command[12]) == ["GTEST_FILTER=GpuBlendTest.*:Gpu*Test.Draws*,GTEST_PROBE=a\\,b,HAYLEN_TEST_GRAPHICS_API=vulkan"]
        assert "--esa" not in tests.launch_command("SERIAL", None, {"HOME": "/home/me"})

    def test_a_shard_runs_the_app_that_another_machine_built_and_builds_nothing(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path)
        monkeypatch.setattr(AndroidTestDevice, "abi", lambda self: "x86_64")
        monkeypatch.setattr(AndroidTestDevice, "__enter__", lambda self: "SERIAL")
        monkeypatch.setattr(AndroidTestDevice, "__exit__", lambda self, *failure: None)
        monkeypatch.setattr(AndroidGpuTests, "copy_results", lambda self, serial, output: None)
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))})
        tests = AndroidGpuTests(recorded.context)
        with pytest.raises(BuildError, match='Build them with "haylen engine test --gpu --target android --build-only"'):
            tests.run_built("Debug", "vulkan", None, SuiteShard(2, 3))
        assert not recorded.commands

        apk = tmp_path / "android-gpu-tests-x86_64-debug" / "apk" / AndroidGpuTests.APK
        apk.parent.mkdir(parents=True)
        apk.touch()
        with pytest.raises(BuildError, match="quit before it wrote its results"):
            tests.run_built("Debug", "vulkan", None, SuiteShard(2, 3))
        [installed] = [command for command in recorded.commands if "install" in command]
        assert installed[-1] == str(apk)
        [started] = [command for command in recorded.commands if "start" in command]
        assert shlex.split(started[-1]) == ["GTEST_SHARD_INDEX=1,GTEST_TOTAL_SHARDS=3,HAYLEN_TEST_GRAPHICS_API=vulkan"]

    def test_a_named_target_builds_in_the_tree_of_the_tests_without_the_app(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path)
        monkeypatch.setattr(AndroidTestDevice, "abi", lambda self: "x86_64")
        monkeypatch.setattr(EngineTree, "ensure", lambda self, command: None)
        monkeypatch.setattr(AndroidGpuTests, "configure_command", lambda self, tree, abi, configuration: [])
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))})
        tree = AndroidGpuTests(recorded.context).build("Debug", None, ["haylen-shader-packages"])
        assert tree.folder == tmp_path / "android-gpu-tests-x86_64-debug"
        [building] = recorded.commands
        assert building[building.index("--target") + 1 :][:1] == ["haylen-shader-packages"]

    @staticmethod
    def packages(listed: str, command: list[str]) -> str:
        """Answers `pm list packages` with the packages of `listed`, which holds every package whose name contains the text that the command asks for."""
        return listed if command[-4:-1] == ["pm", "list", "packages"] else ""

    def test_only_the_test_app_that_an_earlier_run_left_is_uninstalled_before_the_install(self, tmp_path):
        apk = tmp_path / "haylen-gpu-tests.apk"
        helper = f"package:{AndroidGpuTests.APP}.helper\n"
        environment = {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))}
        for listed, uninstalls in ((f"{helper}package:{AndroidGpuTests.APP}\n", [["uninstall", AndroidGpuTests.APP]]), (helper, [])):
            recorded = RecordedCommands(tmp_path, environment, functools.partial(AndroidGpuTestsTest.packages, listed))
            AndroidGpuTests(recorded.context).bridge.install_test_app("SERIAL", AndroidGpuTests.APP, apk)
            assert [command[3:] for command in recorded.commands] == [["shell", "pm", "list", "packages", AndroidGpuTests.APP], *uninstalls, ["install", str(apk)]]

    @staticmethod
    def device_without_results(command: list, **_: object) -> Process.Answer:
        """Answers adb for a device that holds no results: the command `exec-out` of adb ends with status 0 even when the command on the device fails, and hands its error text as the output."""
        missing = "test" in command
        return Process.Answer(1 if missing else 0, b"" if missing else b"tar: gpu-test-output: No such file or directory", b"")

    def test_a_run_that_wrote_no_results_copies_nothing(self, tmp_path, monkeypatch):
        opened = []
        monkeypatch.setattr(tarfile, "open", lambda *arguments, **options: opened.append(arguments))
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))}, lambda command: "0" if command[-1] == "get-current-user" else "")
        monkeypatch.setattr(recorded.context.process, "attempt", AndroidGpuTestsTest.device_without_results)
        AndroidGpuTests(recorded.context).copy_results("SERIAL", tmp_path / "gpu-test-output")
        assert opened == []

    @staticmethod
    def booted_emulator(command: list[str]) -> str:
        """Answers adb and the emulator for an emulator of the virtual device "Phone" that booted and that kept a record of every tag that "dumpsys dropbox --print" asks for."""
        if command[-1] == "-list-avds":
            return "Phone"
        if command[-1] == "devices":
            listed = AndroidGpuTestsTest.DyingEmulator.started and AndroidGpuTestsTest.DyingEmulator.answering
            return "List of devices attached\nemulator-5554\tdevice\n" if listed else "List of devices attached\n"
        if command[-4:-1] == ["dumpsys", "dropbox", "--print"]:
            return f"Drop box record of {command[-1]}\n"
        return "1" if command[-1] == "sys.boot_completed" else ""

    @staticmethod
    def dying_device(tmp_path: Path, monkeypatch) -> tuple[AndroidTestDevice, Path, RecordedCommands]:
        """Makes the test device of an emulator that ends when the test says so, with its logs and crash dumps under the folder of the test."""
        crashes = tmp_path / "emu-crash.db"
        (crashes / "completed").mkdir(parents=True)
        monkeypatch.setattr(AndroidGpuTestsTest.DyingEmulator, "crashes", crashes)
        monkeypatch.setattr(AndroidTestDevice, "LOG", tmp_path / "logs" / "android-emulator.log")
        monkeypatch.setattr(AndroidTestDevice, "CRASHES", tmp_path / "logs" / "android-emulator-crashes")
        monkeypatch.setattr(AndroidTestDevice, "DEVICE_LOG", tmp_path / "logs" / "android-device.log")
        monkeypatch.setattr(AndroidGpuTestsTest.DyingEmulator, "started", False)
        monkeypatch.setattr(subprocess, "Popen", AndroidGpuTestsTest.DyingEmulator)
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))}, AndroidGpuTestsTest.booted_emulator)
        device = AndroidTestDevice(recorded.context, AndroidSdk(recorded.context.environment), None)
        return device, crashes, recorded

    def test_an_emulator_that_ends_during_the_run_names_its_log_and_keeps_its_crash_dumps(self, tmp_path, monkeypatch):
        device, crashes, recorded = AndroidGpuTestsTest.dying_device(tmp_path, monkeypatch)

        with device as serial:
            assert serial == "emulator-5554"
            (crashes / "completed" / "hang.dmp").write_bytes(b"dump")
            device.emulator.process.ended = 1

        output = recorded.output.getvalue()
        assert 'The emulator of "Phone" ended while the run used it, so the device went offline.' in output
        assert "android-emulator-crashes" in output
        assert (tmp_path / "logs" / "android-emulator-crashes" / "hang.dmp").read_bytes() == b"dump"
        assert "Storing crashdata in:" in (tmp_path / "logs" / "android-emulator.log").read_text(encoding="utf-8")

    def test_a_crash_dump_counts_by_the_clock_of_the_file_system_that_stamps_it(self, tmp_path, monkeypatch):
        """The file system of Linux stamps files with a clock that trails the clock of Python by up to a tick, so a dump that the emulator wrote right after it started must still count."""
        device, crashes, recorded = AndroidGpuTestsTest.dying_device(tmp_path, monkeypatch)
        ahead = time.time() + 60
        monkeypatch.setattr(time, "time", lambda: ahead)

        with device:
            (crashes / "completed" / "hang.dmp").write_bytes(b"dump")
            device.emulator.process.ended = 1

        assert "the crash dumps it wrote are in" in recorded.output.getvalue()
        assert (tmp_path / "logs" / "android-emulator-crashes" / "hang.dmp").read_bytes() == b"dump"

    def test_an_emulator_that_stops_answering_during_the_run_names_its_log(self, tmp_path, monkeypatch):
        monkeypatch.setattr(AndroidGpuTestsTest.DyingEmulator, "crashes", tmp_path / "emu-crash.db")
        monkeypatch.setattr(AndroidTestDevice, "LOG", tmp_path / "logs" / "android-emulator.log")
        monkeypatch.setattr(AndroidTestDevice, "CRASHES", tmp_path / "logs" / "android-emulator-crashes")
        monkeypatch.setattr(AndroidTestDevice, "DEVICE_LOG", tmp_path / "logs" / "android-device.log")
        monkeypatch.setattr(AndroidGpuTestsTest.DyingEmulator, "started", False)
        monkeypatch.setattr(AndroidGpuTestsTest.DyingEmulator, "answering", True)
        monkeypatch.setattr(subprocess, "Popen", AndroidGpuTestsTest.DyingEmulator)
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path))}, AndroidGpuTestsTest.booted_emulator)

        with AndroidTestDevice(recorded.context, AndroidSdk(recorded.context.environment), None):
            AndroidGpuTestsTest.DyingEmulator.answering = False

        output = recorded.output.getvalue()
        assert 'The emulator of "Phone" stopped answering while the run used it, so the device went offline.' in output
        assert "android-emulator.log" in output
        assert "it wrote no crash dump" in output
        assert "android-device.log" in output
        assert AndroidGpuTestsTest.DyingEmulator.DEVICE_LINE in (tmp_path / "logs" / "android-device.log").read_text(encoding="utf-8")

    def test_the_emulator_takes_half_the_cores_of_the_machine(self, tmp_path, monkeypatch):
        """A runner of continuous integration has four cores and draws the emulator on its processor, so the emulator takes two and leaves two to its renderer."""
        monkeypatch.setattr(os, "cpu_count", lambda: 4)
        device, _, recorded = AndroidGpuTestsTest.dying_device(tmp_path, monkeypatch)

        with device:
            command = device.emulator.process.command

        assert command[command.index("-cores") + 1] == "2"
        assert 'Starting the emulator of "Phone" with 2 cores without a window' in recorded.output.getvalue()

        monkeypatch.setattr(os, "cpu_count", lambda: 1)
        assert AndroidTestDevice.emulator_cores() == 1

    def test_a_run_that_fails_while_the_emulator_answers_keeps_the_records_of_the_system(self, tmp_path, monkeypatch):
        device, _, recorded = AndroidGpuTestsTest.dying_device(tmp_path, monkeypatch)
        monkeypatch.setattr(AndroidTestDevice, "SYSTEM_RECORDS", tmp_path / "logs" / "android-system-records.txt")

        with pytest.raises(BuildError), device:
            raise BuildError("The app did not start.")

        records = (tmp_path / "logs" / "android-system-records.txt").read_text(encoding="utf-8")
        assert all(f"Drop box record of {tag}" in records for tag in AndroidTestDevice.RECORD_TAGS)
        output = recorded.output.getvalue()
        assert "android-system-records.txt" in output
        assert "android-device.log" in output

    def test_a_run_that_passes_keeps_no_records_of_the_system(self, tmp_path, monkeypatch):
        device, _, _ = AndroidGpuTestsTest.dying_device(tmp_path, monkeypatch)
        monkeypatch.setattr(AndroidTestDevice, "SYSTEM_RECORDS", tmp_path / "logs" / "android-system-records.txt")

        with device:
            pass

        assert not (tmp_path / "logs" / "android-system-records.txt").exists()

    def test_the_app_compiles_against_the_newest_platform_of_the_sdk(self, tmp_path):
        sdk = AndroidGpuTestsTest.sdk(tmp_path)
        for name in ("android-34", "android-37.0", "android-37.2", "android-Baklava"):
            (sdk / "platforms" / name).mkdir(parents=True)
            (sdk / "platforms" / name / "android.jar").write_bytes(b"")
        jar, level = AndroidSdk({"ANDROID_HOME": str(sdk)}).platform_jar()
        assert (jar.parent.name, level) == ("android-37.2", 37)

    def test_a_virtual_device_builds_for_the_abi_of_its_configuration(self, tmp_path):
        avd = tmp_path / "avd"
        (avd / "Phone.avd").mkdir(parents=True)
        (avd / "Phone.avd" / "config.ini").write_text("hw.gpu.enabled=yes\nabi.type=arm64-v8a\n", encoding="utf-8")
        (avd / "Phone.ini").write_text(f"path={avd / 'Phone.avd'}\n", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(AndroidGpuTestsTest.sdk(tmp_path)), "ANDROID_AVD_HOME": str(avd)})
        device = AndroidTestDevice(recorded.context, AndroidSdk(recorded.context.environment), None)
        assert device.virtual_device_abi("Phone") == "arm64-v8a"
