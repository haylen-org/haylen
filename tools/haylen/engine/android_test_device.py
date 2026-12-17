import os
import re
import shutil
from pathlib import Path
from typing import BinaryIO

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.android_debug_bridge import AndroidDebugBridge
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidTestDevice:
    """The Android device that the GPU tests run on: the one that `--device` names, the only one connected, or else an emulator of the first virtual device, which it starts without a window and with half the cores of the machine, and shuts down afterwards. With `HAYLEN_TEST_GPU_SOFTWARE=1` that emulator draws through SwiftShader, as a machine without a GPU for it needs. The emulator writes its output into a log of the build folder, and an emulator that ends on its own, before it booted or while the run used it, or that stops answering while the run uses it, leaves the crash dumps it wrote next to that log, which the run names. While the run uses the emulator, every buffer of the log of the device streams into a log of the build folder, so a device that stops answering leaves its last lines there. A run that fails while the emulator answers also keeps the records of the system about apps that stopped responding or crashed, with the stacks of their threads, next to that log, and names both."""

    EMULATOR_PORT = 5554
    BOOT_SECONDS = 300
    # An emulator that the request to end leaves running this long is killed.
    EXIT_SECONDS = 60
    LOG = Repository.LOGS / "android-emulator.log"
    CRASHES = Repository.LOGS / "android-emulator-crashes"
    DEVICE_LOG = Repository.LOGS / "android-device.log"
    SYSTEM_RECORDS = Repository.LOGS / "android-system-records.txt"
    # The tags of the records that the system keeps in its drop box when an app or a part of the system stops responding or crashes, which "dumpsys dropbox" prints one tag at a time.
    RECORD_TAGS = ("system_app_anr", "data_app_anr", "system_server_watchdog", "system_app_native_crash", "data_app_native_crash", "SYSTEM_TOMBSTONE")
    # The bound of each command that reads the records, so a device that stops answering never holds the end of the run.
    RECORD_SECONDS = 60
    # The emulator names the folder of its crash dumps in a line of its output as it starts.
    CRASH_FOLDER = re.compile(r"Storing crashdata in: (.+?), detection")

    def __init__(self, context: ToolingContext, sdk: AndroidSdk, requested: str | None) -> None:
        self.context = context
        self.sdk = sdk
        self.bridge = AndroidDebugBridge(context, sdk)
        self.requested = requested
        self.emulator: Child | None = None
        self.output: BinaryIO | None = None
        self.device_log: Child | None = None
        self.device_output: BinaryIO | None = None
        self.started = 0.0
        self.booted = False
        self.name = ""
        self.serial = ""

    def virtual_devices(self) -> list[str]:
        return self.context.process.capture([self.sdk.emulator, "-list-avds"]).split()

    def virtual_device_abi(self, name: str) -> str:
        """The ABI of a virtual device, from the configuration that Android Studio writes for it."""
        folder = Path(self.context.environment.get("ANDROID_AVD_HOME", Path.home() / ".android" / "avd"))
        for line in (folder / f"{name}.avd" / "config.ini").read_text(encoding="utf-8").splitlines():
            if line.startswith("abi.type="):
                return line.split("=", 1)[1].strip()
        raise UnsupportedTargetError(f'The virtual device "{name}" names no ABI in its configuration. Create it again with the Device Manager of Android Studio.')

    @staticmethod
    def emulator_cores() -> int:
        """The cores that the emulator takes: half of those of the machine. The emulator draws through a renderer on the machine, which runs on its processor where the machine has no GPU for it, such as a runner of continuous integration, so an emulator with every core leaves that renderer without processor time, and the windows of the system stop answering."""
        return max(1, (os.cpu_count() or 2) // 2)

    def first_virtual_device(self) -> str:
        devices = self.virtual_devices()
        if not devices:
            raise UnsupportedTargetError(
                "No Android device is connected and the Android SDK has no virtual device to start. Connect a device, or create a virtual device with the Device Manager of Android Studio."
            )
        return devices[0]

    def uses_connected(self) -> bool:
        return bool(self.requested) or bool(self.bridge.devices())

    def abi(self) -> str:
        """The ABI that the tests build for, which is the one of the device they will run on."""
        if self.uses_connected():
            return self.bridge.abi(self.bridge.device(self.requested))
        return self.virtual_device_abi(self.first_virtual_device())

    def __enter__(self) -> str:
        if self.uses_connected():
            self.serial = self.bridge.device(self.requested)
            return self.serial

        self.name = self.first_virtual_device()
        self.serial = f"emulator-{AndroidTestDevice.EMULATOR_PORT}"
        cores = AndroidTestDevice.emulator_cores()
        self.context.terminal.step(f'Starting the emulator of "{self.name}" with {cores} cores without a window')
        software = ["-gpu", "swiftshader_indirect"] if self.context.environment.get("HAYLEN_TEST_GPU_SOFTWARE") == "1" else []
        options = ["-port", str(AndroidTestDevice.EMULATOR_PORT), "-cores", str(cores), "-no-window", "-no-audio", "-no-boot-anim", "-no-snapshot-save"]
        command = [self.sdk.emulator, "-avd", self.name, *options, *software]
        AndroidTestDevice.LOG.parent.mkdir(parents=True, exist_ok=True)
        Folders.remove(AndroidTestDevice.CRASHES)
        self.output = AndroidTestDevice.LOG.open("wb")
        # The file system stamps the crash dumps with a clock of its own, which can trail the clock of Python by a tick, so the start is the stamp of the log it just created.
        self.started = AndroidTestDevice.LOG.stat().st_mtime
        self.emulator = self.context.process.spawn(command, output=self.output)
        try:
            self.wait_for_boot()
            self.booted = True
        except BaseException:
            self.__exit__()
            raise
        self.follow_device_log()
        return self.serial

    def follow_device_log(self) -> None:
        """Streams every buffer of the log of the booted emulator, the kernel and the system among them, into the log of the device until the run ends."""
        self.device_output = AndroidTestDevice.DEVICE_LOG.open("wb")
        command = self.bridge.command(self.serial, "logcat", "-b", "all", "-v", "threadtime")
        self.device_log = self.context.process.spawn(command, output=self.device_output)

    def wait_for_boot(self) -> None:
        deadline = self.context.clock.monotonic() + AndroidTestDevice.BOOT_SECONDS
        while self.serial not in self.bridge.devices() or self.bridge.property(self.serial, "sys.boot_completed") != "1":
            if self.emulator.poll() is not None:
                raise BuildError(f'The emulator of "{self.name}" ended before it started. {self.evidence()}')
            if self.context.clock.monotonic() > deadline:
                raise BuildError(f'The emulator of "{self.name}" did not start within {AndroidTestDevice.BOOT_SECONDS} seconds. Its output is in `{Repository.shown(AndroidTestDevice.LOG)}`.')
            self.context.clock.sleep(2)

    def __exit__(self, failure: type[BaseException] | None = None, *_: object) -> None:
        if self.emulator is None:
            return
        if self.booted and self.emulator.poll() is not None:
            self.context.terminal.warning(f'The emulator of "{self.name}" ended while the run used it, so the device went offline. {self.evidence()}')
        elif self.booted and self.serial not in self.bridge.devices():
            self.context.terminal.warning(f'The emulator of "{self.name}" stopped answering while the run used it, so the device went offline. {self.evidence()}')
        elif self.booted and failure is not None:
            self.keep_records()
        if self.device_log is not None:
            self.device_log.stop(AndroidTestDevice.EXIT_SECONDS)
            self.device_log = None
            self.device_output.close()
            self.device_output = None
        # The emulator ends on its own once the console asks it to, and is killed when it does not.
        try:
            self.context.process.attempt([self.sdk.adb, "-s", self.serial, "emu", "kill"], seconds=AndroidTestDevice.EXIT_SECONDS)
        except HaylenError as error:
            self.context.terminal.warning(error.message)
        if self.emulator.wait(AndroidTestDevice.EXIT_SECONDS) is None:
            self.emulator.kill()
            self.emulator.wait(AndroidTestDevice.EXIT_SECONDS)
        self.emulator = None
        self.booted = False
        self.output.close()
        self.output = None

    def keep_records(self) -> None:
        """Writes the records that the system keeps about apps and parts of the system that stopped responding or crashed, and names them with the log of the device."""
        with AndroidTestDevice.SYSTEM_RECORDS.open("w", encoding="utf-8") as written:
            for tag in AndroidTestDevice.RECORD_TAGS:
                command = self.bridge.command(self.serial, "shell", "dumpsys", "dropbox", "--print", tag)
                try:
                    printed = self.context.process.attempt(command, seconds=AndroidTestDevice.RECORD_SECONDS)
                except HaylenError as error:
                    written.write(f"{error.message}\n")
                    continue
                written.write(printed.text + printed.error_text)
        log = Repository.shown(AndroidTestDevice.DEVICE_LOG)
        records = Repository.shown(AndroidTestDevice.SYSTEM_RECORDS)
        self.context.terminal.info(f"The log of the device is in `{log}`, and the records of the system about apps that stopped responding or crashed are in `{records}`.")

    def evidence(self) -> str:
        """Copies the crash dumps that the emulator wrote since it started next to its log, and names where its output and those dumps are."""
        self.output.flush()
        shown = f"Its output is in `{Repository.shown(AndroidTestDevice.LOG)}`"
        if self.device_log is not None:
            shown += f", the log of the device up to then is in `{Repository.shown(AndroidTestDevice.DEVICE_LOG)}`"
        named = AndroidTestDevice.CRASH_FOLDER.search(AndroidTestDevice.LOG.read_text(encoding="utf-8", errors="replace"))
        dumps = [dump for dump in Path(named.group(1)).rglob("*.dmp") if dump.stat().st_mtime >= self.started] if named else []
        if not dumps:
            return f"{shown}, and it wrote no crash dump."
        AndroidTestDevice.CRASHES.mkdir(parents=True, exist_ok=True)
        for dump in dumps:
            shutil.copy2(dump, AndroidTestDevice.CRASHES / dump.name)
        return f"{shown}, and the crash dumps it wrote are in `{Repository.shown(AndroidTestDevice.CRASHES)}`."
