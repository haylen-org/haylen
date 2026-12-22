from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidDebugBridge:
    """The `adb` of the Android SDK, through which the tooling finds the connected devices and emulators and reads what they run."""

    # The build characteristic of the devices of Wear OS.
    WATCH = "watch"
    # The bound of the uninstall of an app.
    UNINSTALL_SECONDS = 120

    def __init__(self, context: ToolingContext, sdk: AndroidSdk) -> None:
        self.context = context
        self.sdk = sdk

    def command(self, serial: str, *arguments: object) -> list[object]:
        """The command line of `adb` for one device."""
        return [self.sdk.adb, "-s", serial, *arguments]

    def devices(self) -> list[str]:
        """The serials of the devices and emulators that are connected and ready."""
        lines = self.context.process.capture([self.sdk.adb, "devices"]).splitlines()[1:]
        return [line.split()[0] for line in lines if line.strip().endswith("device")]

    def device(self, requested: str | None) -> str:
        """The device that `--device` names, or the only one that is connected."""
        devices = self.devices()
        if requested:
            if requested not in devices:
                raise UnsupportedTargetError(f'The device "{requested}" is not a connected Android device. {UnsupportedTargetError.DEVICES_HINT}')
            return requested
        if not devices:
            raise UnsupportedTargetError(f'Name the Android device with "--device", because none is connected. {UnsupportedTargetError.DEVICES_HINT}')
        if len(devices) > 1:
            names = ", ".join(f'"{name}"' for name in devices)
            raise UnsupportedTargetError(f'Name the Android device with "--device", because {len(devices)} are connected: {names}. {UnsupportedTargetError.DEVICES_HINT}')
        return devices[0]

    def holds(self, serial: str, package: str) -> bool:
        """Whether an app of the package is installed on the device, which `pm` lists among the packages whose names contain the text it takes."""
        listed = self.context.process.capture(self.command(serial, "shell", "pm", "list", "packages", package)).splitlines()
        return f"package:{package}" in (line.strip() for line in listed)

    def install_test_app(self, serial: str, package: str, apk: Path) -> None:
        """Installs a test app of the tooling after it uninstalls the copy that an earlier run left on the device, which a run that ended before its own uninstall leaves behind and another build tree may have signed with another key. Only the test apps of the tooling go through here, never the app of a developer, whose data an uninstall would take."""
        if self.holds(serial, package):
            self.context.process.run(self.command(serial, "uninstall", package))
        self.context.process.run(self.command(serial, "install", apk))

    def uninstall(self, serial: str, package: str) -> None:
        """Uninstalls an app that a run installed as the run ends, and warns with what to do when the app stays."""
        left = f'The app "{package}" stays installed on "{serial}". Uninstall it with "adb -s {serial} uninstall {package}".'
        self.context.process.settle(self.command(serial, "uninstall", package), seconds=AndroidDebugBridge.UNINSTALL_SECONDS, left=left)

    def user(self, serial: str) -> str:
        """The current user of the device, which runs the apps that the tooling starts and keeps the files of its apps apart from those of other users. A device whose system user runs headless, such as an Android Automotive OS emulator, runs them as another user than the system user."""
        user = self.context.process.capture(self.command(serial, "shell", "am", "get-current-user")).strip()
        if not user.isdigit():
            raise BuildError(f'The device "{serial}" does not report its current user, so the tooling cannot read the files of the test apps there.')
        return user

    def run_as(self, serial: str, channel: str, package: str, *arguments: object) -> list[object]:
        """The command line of `adb` that runs a command in the files of a debuggable app of the current user of the device, through the `shell` or `exec-out` of adb, since the files of an app are its own."""
        return self.command(serial, channel, "run-as", package, "--user", self.user(serial), *arguments)

    def property(self, serial: str, name: str) -> str:
        return self.context.process.capture(self.command(serial, "shell", "getprop", name)).strip()

    def is_watch(self, serial: str) -> bool:
        """Whether a device runs Wear OS, whose build characteristics hold `watch`."""
        return AndroidDebugBridge.WATCH in self.property(serial, "ro.build.characteristics").split(",")

    def watch(self, phone: str, requested: str | None) -> str | None:
        """The Wear OS watch of the companion of an app on a phone: the one that `--watch` names, or else the only watch that adb reaches besides the phone, since adb does not report which watch a phone pairs with, or None when it reaches none."""
        watches = [serial for serial in self.devices() if serial != phone and self.is_watch(serial)]
        if requested and requested not in watches:
            raise UnsupportedTargetError(
                f'The device "{requested}" is no Wear OS watch that adb reaches. Start the watch or its emulator, or name another one with "--watch". {UnsupportedTargetError.DEVICES_HINT}'
            )
        if requested:
            return requested
        if len(watches) > 1:
            names = ", ".join(f'"{watch}"' for watch in watches)
            raise UnsupportedTargetError(f'Name the watch of the companion with "--watch", because adb reaches {len(watches)} watches: {names}. {UnsupportedTargetError.DEVICES_HINT}')
        return watches[0] if watches else None

    def abi(self, serial: str) -> str:
        """The ABI that a device runs, which must be one that the engine builds for."""
        abi = self.property(serial, "ro.product.cpu.abi")
        if abi not in AndroidNdk.ABIS:
            names = ", ".join(f'"{name}"' for name in AndroidNdk.ABIS)
            raise UnsupportedTargetError(f'The device "{serial}" runs "{abi}", while the engine builds for {names}. Use a device or an emulator of one of those.')
        return abi

    def name(self, serial: str) -> str:
        """The name that people know a device by: the virtual device of an emulator, or the model of a phone, a tablet or a TV."""
        if serial.startswith("emulator-"):
            return self.context.process.capture(self.command(serial, "emu", "avd", "name")).splitlines()[0].strip()
        return self.property(serial, "ro.product.model")
