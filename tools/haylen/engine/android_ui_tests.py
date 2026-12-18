import io
import re
import tarfile
from collections.abc import Sequence
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_test_device import AndroidTestDevice
from haylen.engine.device_farm_ui_tests import DeviceFarmUiTests
from haylen.engine.ui_test_run import UiTestRun
from haylen.model.configuration import Configuration
from haylen.model.product_folders import ProductFolders
from haylen.model.product_request import ProductRequest
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.report_printer import ReportPrinter
from haylen.toolchains.android_debug_bridge import AndroidDebugBridge
from haylen.toolchains.android_sdk import AndroidSdk
from haylen.toolchains.gradle import Gradle


class AndroidUiTests:
    """Runs the UI tests of an app on an Android device or emulator: the app builds through the pipeline for the ABI of the device, and the runner of `engine/tests/ui/android` builds with the Kotlin tests of the folder `ui-tests/android` of the app into a test APK that instruments itself. Its instrumentation drives the installed app through UI Automator, the dialogs, the notifications, the home screen, the recent apps and the back button of the system included. A test that turns the device asks the run in a status of its report, and the run turns the emulator by its accelerometer through the console of the emulator, which an app that follows the sensor obeys, and gives the accelerometer back its reading after the run. The run fails on a failed test, copies back the screenshots of the tests, uninstalls the app and the runner, and shuts down an emulator that it started."""

    PROJECT = Repository.ENGINE / "tests" / "ui" / "android"
    # The test APK of the runner instruments itself, so the device holds only the app and that APK, which takes the identifier of the app with ".test", as Android names the tests of an app, so the runners of two apps never replace each other on a device.
    RUNNER_SUFFIX = ".test"
    INSTRUMENTATION_RUNNER = "androidx.test.runner.AndroidJUnitRunner"
    # The package of the Kotlin tests of every app, whose classes "--ui-test" names.
    PACKAGE = "com.haylen.app.uitests"
    # The folder of the screenshots in the files of the runner on the device.
    DEVICE_OUTPUT = "ui-tests"
    # The files that the tests save in that folder: the screenshots and the reports of the state of the keyboard that a failed test keeps.
    RESULT_SUFFIXES = (".png", ".txt")
    # The file of the log of the device after a failed run, next to the screenshots of the run.
    DEVICE_LOG = "logcat.txt"
    # The bound of each command that copies the log or the results of the tests from the device.
    COPY_SECONDS = 300
    # The bound of each command that gives the device back a setting or a reading of the run.
    RESTORE_SECONDS = 60
    # The line of the output of "am instrument -r" that starts the status of a test, which the bound of the start of the run waits for.
    STARTED = re.compile(r"INSTRUMENTATION_STATUS: (test|class)=")
    FARM_ABI = "arm64-v8a"
    # The secure settings that the run sets while the tests run and gives back afterwards: that the person saw the hint of full screen apps, which covers an app the first time it hides the bars of the system, and that the keyboard of the system shows while a hardware keyboard is attached, as the setting "Use on-screen keyboard" of Android says, since an emulator reports the keyboard of the machine it runs on as one and the tests type as a person does on a phone.
    SETTINGS: ClassVar[dict[str, str]] = {"immersive_mode_confirmations": "confirmed", "show_ime_with_hard_keyboard": "1"}
    # The result that "am instrument" reports when every test passed.
    PASSED = "INSTRUMENTATION_CODE: -1"
    FAILED = "INSTRUMENTATION_STATUS_CODE: -2"
    # The status of a test that asks the run to turn the device until the display takes a rotation, a quarter turn from 0 to 3 from the natural orientation of the device, which "turnDevice" of the tests sends.
    TURN = re.compile(r"^INSTRUMENTATION_STATUS: haylenTurn=([0-3])$")
    # The reading of the accelerometer that holds the device in each rotation of the display, the push that holds it up in meters per second squared along the axes of the device, so the side that faces down turns the display.
    GRAVITY = 9.80665
    ACCELERATIONS: ClassVar[dict[int, tuple[float, ...]]] = {0: (0.0, GRAVITY, 0.0), 1: (GRAVITY, 0.0, 0.0), 2: (0.0, -GRAVITY, 0.0), 3: (-GRAVITY, 0.0, 0.0)}
    # The answer of the console of the emulator to "sensor get acceleration", such as "acceleration = 0:9.77631:0.812349".
    READING = re.compile(r"^acceleration = (\S+)$", re.MULTILINE)

    def __init__(self, context: ToolingContext, pipeline: AppPipeline) -> None:
        self.context = context
        self.pipeline = pipeline
        self.sdk = AndroidSdk(context.environment)
        self.bridge = AndroidDebugBridge(context, self.sdk)
        self.kept_acceleration: str | None = None

    @staticmethod
    def runner(identifier: str) -> str:
        """The package of the test APK of the runner that drives the app of the identifier."""
        return f"{identifier}{AndroidUiTests.RUNNER_SUFFIX}"

    @staticmethod
    def instrument(identifier: str, classes: Sequence[str] = ()) -> list[str]:
        """The arguments of `adb shell` that run the tests of the runner of the app of the identifier, the classes that it names alone or every class, wait for them and report each test in its raw form."""
        command = ["am", "instrument", "-w", "-r"]
        if classes:
            command += ["-e", "class", ",".join(f"{AndroidUiTests.PACKAGE}.{name}" for name in classes)]
        return [*command, f"{AndroidUiTests.runner(identifier)}/{AndroidUiTests.INSTRUMENTATION_RUNNER}"]

    def gradle(self, tests: Path, identifier: str, builds: Path) -> list[object]:
        """The command that builds the test APK of the runner with the Kotlin tests of the app, which drives the app of the identifier, into the build folder of the engine."""
        tasks = [":runner:assembleDebug"]
        command: list[object] = [Gradle.path(self.context), "-p", AndroidUiTests.PROJECT, *tasks, f"--max-workers={self.context.jobs}", "--project-cache-dir", builds / "gradle-cache"]
        return [*command, f"-PhaylenUiTests={tests}", f"-PhaylenUiApp={identifier}", f"-PhaylenBuildDirectory={builds}"]

    def build(self, folder: Path, tests: Path, configuration: str, abi: str) -> tuple[Path, Path, str]:
        """Builds the APK of the app for the ABI and the test APK of the runner, and returns both with the identifier of the app."""
        request = ProductRequest(folder, "android", Configuration(configuration), Configuration.RELEASE, (abi,))
        product = self.pipeline.build(self.pipeline.prepare(self.pipeline.resolve(request, build_sdk=True)))
        ReportPrinter.verification(self.pipeline.verify(product), self.context.terminal, f"`{Repository.shown(product.path)}`")
        identifier = product.prepared.product.app.identifier

        builds = Repository.ENGINE_BUILDS / "android-ui-tests"
        self.context.terminal.step(f"Building the UI test runner in `{Repository.shown(builds)}`")
        self.context.process.run(self.gradle(tests, identifier, builds), env=self.context.environment)
        return product.path, builds / "runner" / "outputs" / "apk" / "debug" / "runner-debug.apk", identifier

    def run_on_farm(self, folder: Path, tests: Path, configuration: str, devices: Sequence[str]) -> dict[str, object]:
        """Runs the tests on the phones of Device Farm, which run the 64-bit ARM ABI."""
        app, runner, _ = self.build(folder, tests, configuration, AndroidUiTests.FARM_ABI)
        return DeviceFarmUiTests(self.context).run("android", app, runner, devices, ProductFolders.app_folder(folder) / "ui-tests" / "device-farm-android")

    def run(self, folder: Path, tests: Path, configuration: str, requested: str | None, classes: Sequence[str] = ()) -> dict[str, object]:
        device = AndroidTestDevice(self.context, self.sdk, requested)
        app, runner, identifier = self.build(folder, tests, configuration, device.abi())
        output = ProductFolders.app_folder(folder) / "ui-tests" / "android"
        Folders.remove(output)
        output.mkdir(parents=True)
        with device as serial:
            name = self.bridge.name(serial)
            self.context.terminal.step(f'Installing the app and the UI test runner on "{name}"')
            self.context.process.run(self.bridge.command(serial, "install", "-r", app))
            self.bridge.install_test_app(serial, AndroidUiTests.runner(identifier), runner)
            self.context.terminal.step(f'Running the UI tests on "{name}"')
            kept = {setting: self.setting(serial, setting) for setting in AndroidUiTests.SETTINGS}
            for setting, value in AndroidUiTests.SETTINGS.items():
                self.context.process.run(self.bridge.command(serial, "shell", "settings", "put", "secure", setting, value))
            try:
                self.instrument_on(serial, identifier, classes)
            except BuildError:
                self.keep_log(serial, output)
                raise
            finally:
                for setting, value in kept.items():
                    self.restore_setting(serial, setting, value)
                self.restore_acceleration(serial)
                self.copy_results(serial, identifier, output)
                for package in (identifier, AndroidUiTests.runner(identifier)):
                    self.bridge.uninstall(serial, package)
        if any(output.iterdir()):
            self.context.terminal.info(f"The screenshots of the UI tests are in `{Repository.shown(output)}`.")
        self.context.terminal.success(f'The UI tests passed on "{name}".')
        return {"app": str(folder), "target": "android", "device": name, "screenshots": str(output)}

    def setting(self, serial: str, name: str) -> str | None:
        """The value of a secure setting of the device, or None when the device has none."""
        value = self.context.process.capture(self.bridge.command(serial, "shell", "settings", "get", "secure", name)).strip()
        return None if value == "null" else value

    def restore_setting(self, serial: str, name: str, value: str | None) -> None:
        """Gives a secure setting back the value it had before the run, which deletes one that the device did not have, and warns with what to do when the device keeps the value of the run. The command "adb shell" joins its arguments into one command line for the shell of the device, which drops an empty word, so an empty value travels quoted."""
        action = ["delete", "secure", name] if value is None else ["put", "secure", name, value or "''"]
        command = self.bridge.command(serial, "shell", "settings", *action)
        left = f'The device "{serial}" keeps the value of the run in its secure setting "{name}". Give it back with "{Terminal.command_line([str(part) for part in command])}".'
        self.context.process.settle(command, seconds=AndroidUiTests.RESTORE_SECONDS, left=left)

    def instrument_on(self, serial: str, identifier: str, classes: Sequence[str]) -> None:
        """Runs the instrumentation of the runner of the app of the identifier, prints its report as it comes, answers the tests that turn the device and fails unless it reports that every test passed."""
        command = self.bridge.command(serial, "shell", *AndroidUiTests.instrument(identifier, classes))
        lines = UiTestRun(self.context, AndroidUiTests.STARTED, lambda line: self.answer(serial, line)).run(command, self.context.environment)
        if not AndroidUiTests.passed(lines):
            raise BuildError("The UI tests failed, and the report above shows which ones and why.")

    @staticmethod
    def is_emulator(serial: str) -> bool:
        """Whether the device is an emulator, whose console takes the commands of "adb emu"."""
        return serial.startswith("emulator-")

    def acceleration(self, serial: str) -> str:
        """The reading of the accelerometer of the emulator, in the form that "sensor set acceleration" takes."""
        answer = self.context.process.capture(self.bridge.command(serial, "emu", "sensor", "get", "acceleration"))
        reading = AndroidUiTests.READING.search(answer)
        if reading is None:
            raise BuildError(f'The emulator "{serial}" does not report the reading of its accelerometer, so the run cannot turn it.')
        return reading[1]

    @staticmethod
    def turned(rotation: int) -> str:
        """The reading of the accelerometer that turns the display to the rotation, in the form that "sensor set acceleration" takes."""
        return ":".join(f"{axis:g}" for axis in AndroidUiTests.ACCELERATIONS[rotation])

    def answer(self, serial: str, line: str) -> None:
        """Turns the emulator when the line asks for it, keeping the reading of its accelerometer before the first turn. A test asks only on an emulator, since a physical device turns only in the hands of a person, so the test fails there before it asks, and an emulator without an accelerometer, such as one of Android Automotive OS, runs every test that does not turn it."""
        request = AndroidUiTests.TURN.match(line.strip())
        if request is not None:
            if self.kept_acceleration is None:
                self.kept_acceleration = self.acceleration(serial)
            self.context.process.run(self.bridge.command(serial, "emu", "sensor", "set", "acceleration", AndroidUiTests.turned(int(request[1]))))

    def restore_acceleration(self, serial: str) -> None:
        """Gives the accelerometer of an emulator that a test turned the reading it had before the first turn."""
        if self.kept_acceleration is None:
            return

        command = self.bridge.command(serial, "emu", "sensor", "set", "acceleration", self.kept_acceleration)
        left = f'The accelerometer of the emulator "{serial}" keeps the turn of the run. Give it back with "{Terminal.command_line([str(part) for part in command])}".'
        self.context.process.settle(command, seconds=AndroidUiTests.RESTORE_SECONDS, left=left)
        self.kept_acceleration = None

    @staticmethod
    def passed(lines: list[str]) -> bool:
        """Whether the report of "am instrument -r" says that the run ended and that no test failed, which a status code of -2 marks."""
        stripped = [line.strip() for line in lines]
        return AndroidUiTests.PASSED in stripped and AndroidUiTests.FAILED not in stripped

    def keep_log(self, serial: str, output: Path) -> None:
        """Keeps the log of the device after a failed run next to the screenshots, so a run on a machine that nobody watches, such as continuous integration, tells what the app and the system did meanwhile. A log that cannot be read warns instead of failing, so it never hides the failure of the run."""
        path = output / AndroidUiTests.DEVICE_LOG
        try:
            dumped = self.context.process.attempt(self.bridge.command(serial, "logcat", "-d", "-v", "threadtime"), seconds=AndroidUiTests.COPY_SECONDS)
        except HaylenError as error:
            self.context.terminal.warning(error.message, f'The log of the device "{serial}" during the UI tests was not kept.')
            return
        path.write_text(dumped.text + dumped.error_text, encoding="utf-8")
        self.context.terminal.info(f"The log of the device during the UI tests is in `{Repository.shown(path)}`.")

    def copy_results(self, serial: str, identifier: str, output: Path) -> None:
        """Copies the screenshots and the failure reports that the tests saved in the files of the runner of the app of the identifier in the current user of the device, which a debuggable app lets adb read. A run whose tests saved none, such as one that passed before its first screenshot, leaves no folder to copy. The copy runs as the run ends and warns instead of failing, so it never hides how the run ended."""
        runner = AndroidUiTests.runner(identifier)
        folder = f"files/{AndroidUiTests.DEVICE_OUTPUT}"
        lost = f'The screenshots of the UI tests on "{serial}" were not copied into `{Repository.shown(output)}`.'
        try:
            exists = self.context.process.attempt(self.bridge.run_as(serial, "shell", runner, "test", "-d", folder), seconds=AndroidUiTests.COPY_SECONDS)
            if exists.code != 0:
                return
            command = self.bridge.run_as(serial, "exec-out", runner, "tar", "-c", "-C", "files", AndroidUiTests.DEVICE_OUTPUT)
            archived = self.context.process.attempt(command, seconds=AndroidUiTests.COPY_SECONDS)
        except HaylenError as error:
            # The copy runs as the run ends, so its failure never hides how the run ended.
            self.context.terminal.warning(error.message, lost)
            return
        if archived.code != 0:
            self.context.terminal.warning(f'The command "adb" failed with exit code {archived.code} while it read the screenshots of the UI tests.', lost)
            return
        with tarfile.open(fileobj=io.BytesIO(archived.output)) as archive:
            for member in archive.getmembers():
                if member.isfile() and member.name.endswith(AndroidUiTests.RESULT_SUFFIXES):
                    (output / Path(member.name).name).write_bytes(archive.extractfile(member).read())
