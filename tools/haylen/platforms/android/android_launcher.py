import shlex
import threading
from collections.abc import Mapping

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.development.development_reach import DevelopmentReach
from haylen.development.running_app import RunningApp
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.device import Device
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.android.android_bundle_install import AndroidBundleInstall
from haylen.platforms.android.android_companion import AndroidCompanion
from haylen.platforms.android.android_gradle_build import AndroidGradleBuild
from haylen.platforms.android.android_native_build import AndroidNativeBuild
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.toolchains.android_debug_bridge import AndroidDebugBridge
from haylen.toolchains.android_sdk import AndroidSdk
from haylen.toolchains.android_virtual_devices import AndroidVirtualDevices


class AndroidLauncher:
    """Lists the Android devices and emulators that adb reaches, and runs a built app on one of them: it installs the APK, or the bundle of a release whose asset packs Google Play delivers after the install, starts the app from its launcher intent and streams the log of its process, filtered to the lines of the engine, of the plugins of the app and the crashes of its Java code, until the app ends or the developer quits. Android starts apps without a command line, so the address of the development server and the development environment of the plugins travel as extras of the intent, which only a debuggable app reads, and the port of the server reaches the device through `adb reverse`, which the run removes when it ends. The app stays installed, as the developer expects of a run, and the Wear OS app of a companion installs on the watch that `--watch` names or on the only watch that adb reaches."""

    ACTIVITY = "dev.haylen.HaylenActivity"
    DEVELOPMENT_EXTRA = "dev.haylen.developmentServer"
    # The extra of the launch arguments of the app, which the activity of every app reads.
    ARGUMENTS_EXTRA = "dev.haylen.arguments"
    # The extra of the development environment, whose variables the activity of a debuggable app sets before the engine loads.
    ENVIRONMENT_EXTRA = "dev.haylen.environment"
    # The log shows the lines of the engine as the engine writes them, the lines of the plugins, which log under their id, and the crashes of the Java code with their level and tag.
    LOG_TAG = "haylen"
    CRASH_TAG = "AndroidRuntime"
    POLL_SECONDS = 1.0
    # The bound of a command of adb that asks a device a question or undoes a setting.
    ANSWER_SECONDS = 30
    SYSTEM = "Android"
    ANDROID_AUTO = "Android Auto"
    # The state of a virtual device that no emulator runs and of the desktop head unit, which the developer starts.
    OFF = "off"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.sdk = AndroidSdk(context.environment)
        self.bridge = AndroidDebugBridge(context, self.sdk)

    def devices(self) -> tuple[Device, ...]:
        """The devices and emulators that adb reaches, with their model or virtual device and their version of Android, and the ones it cannot use yet with their state, then the virtual devices of this machine that no emulator runs, such as the emulators of watches of Wear OS and of cars of Android Automotive OS, and the desktop head unit of Android Auto, all off, since a run reaches only what runs."""
        found = []
        for line in self.context.process.capture([self.sdk.adb, "devices"]).splitlines()[1:]:
            if not line.strip():
                continue
            serial, state = line.split()[:2]
            kind = "emulator" if serial.startswith("emulator-") else "device"
            if state != "device":
                found.append(Device(identifier=serial, name=serial, kind=kind, system=AndroidLauncher.SYSTEM, version="", state=state, targets=(AndroidPlatform.TARGET.name,)))
                continue
            version = self.bridge.property(serial, "ro.build.version.release")
            found.append(Device(identifier=serial, name=self.bridge.name(serial), kind=kind, system=AndroidLauncher.SYSTEM, version=version, state="ready", targets=(AndroidPlatform.TARGET.name,)))

        running = {device.name for device in found if device.kind == "emulator"}
        virtual = AndroidVirtualDevices(self.sdk)
        for entry in virtual.entries():
            if entry.name not in running:
                found.append(
                    Device(
                        identifier=entry.name,
                        name=entry.display_name,
                        kind="emulator",
                        system=AndroidLauncher.SYSTEM,
                        version=entry.version,
                        state=AndroidLauncher.OFF,
                        targets=(AndroidPlatform.TARGET.name,),
                    )
                )
        head_unit = virtual.head_unit_version()
        if head_unit is not None:
            found.append(
                Device(
                    identifier=AndroidVirtualDevices.HEAD_UNIT_PROGRAM,
                    name="Desktop Head Unit",
                    kind="head unit",
                    system=AndroidLauncher.ANDROID_AUTO,
                    version=head_unit,
                    state=AndroidLauncher.OFF,
                    targets=(),
                )
            )
        return tuple(found)

    def serial(self, requested: str | None) -> str:
        """The connected device that a run plays on, which `--device` names or which is the only one connected. A virtual device that no emulator runs and the desktop head unit, which `haylen devices` lists, need a step of the developer first, which the error names."""
        if requested == AndroidVirtualDevices.HEAD_UNIT_PROGRAM:
            raise UnsupportedTargetError(
                f'The desktop head unit shows the car display of Android Auto from a connected phone, which runs the app. Run the app on the phone with "--device", then start "{AndroidVirtualDevices.HEAD_UNIT_PROGRAM}" from the Android SDK and connect it to the phone.'
            )
        if requested and requested not in self.bridge.devices() and AndroidVirtualDevices(self.sdk).entry(requested) is not None:
            raise UnsupportedTargetError(
                f'The virtual device "{requested}" is off. Start it from the Device Manager of Android Studio or with "emulator -avd {requested}", then run the command again.'
            )
        return self.bridge.device(requested)

    @staticmethod
    def log_line(line: str) -> str | None:
        """Turns a line of logcat in its "tag" format into the line that the terminal shows: a line of the engine as the engine wrote it, a line of another tag with its level and tag in front, and nothing for the lines where logcat names the buffer it starts."""
        if line.startswith("--------- beginning of"):
            return None
        prefix, separator, message = line.partition(": ")
        if separator and prefix[1:2] == "/" and prefix[2:].strip() == AndroidLauncher.LOG_TAG:
            return message
        return line

    def pid(self, serial: str, package: str) -> str:
        """The process of an app on a device, or an empty text when it runs none."""
        answer = self.context.process.attempt(self.bridge.command(serial, "shell", "pidof", package), seconds=AndroidLauncher.ANSWER_SECONDS)
        return answer.text.strip()

    def architectures(self, requested: str | None) -> tuple[str, ...]:
        """The ABI of the connected device that a run plays on, the one that `--device` names or the only one connected, which the run builds alone, as a debug build for one device does on Android."""
        return (self.bridge.abi(self.serial(requested)),)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        resolved = product.prepared.product
        serial = self.serial(launch.device)
        abi = self.bridge.abi(serial)
        abis = [project.target.abi for project in resolved.projects]
        if abi not in abis:
            built = ", ".join(f'"{name}"' for name in abis)
            raise UnsupportedTargetError(
                f'The device "{serial}" runs "{abi}", and the app was built for {built}. Build it for the device with "--architecture {abi}", or with every ABI of the target.'
            )
        name = self.bridge.name(serial)
        package = resolved.app.identifier
        shipped = product.prepared.project / AndroidNativeBuild.PACKAGE

        with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, shipped) as run:
            self.install(product, serial, name)
            self.install_companion(product, serial, launch.watch)
            forward = f"tcp:{run.port}" if run.port is not None else None
            if forward is not None:
                self.context.process.run(self.bridge.command(serial, "reverse", forward, forward))
            try:
                self.start(serial, package, run.address, launch.arguments, run.environment)
                pid = self.pid(serial, package)
                if not pid:
                    raise BuildError(f'The app "{package}" stopped as soon as it started. Its log stays on the device, which "adb -s {serial} logcat" shows.')
                run.show(f'{name} ("{serial}")', lambda: self.stop(run, serial, package))
                threading.Thread(target=self.watch, args=(run, serial, package, pid), daemon=True).start()
                filters = [f"{AndroidLauncher.LOG_TAG}:V", *(f"{plugin.id}:V" for plugin in resolved.plugins), f"{AndroidLauncher.CRASH_TAG}:E", "*:S"]
                run.follow(self.bridge.command(serial, "logcat", "-v", "tag", f"--pid={pid}", *filters), line=AndroidLauncher.log_line)
            finally:
                if forward is not None:
                    left = f'The device "{serial}" still forwards "{forward}" to this machine. Remove it with "adb -s {serial} reverse --remove {forward}".'
                    self.context.process.settle(self.bridge.command(serial, "reverse", "--remove", forward), seconds=AndroidLauncher.ANSWER_SECONDS, left=left)

    def install(self, product: BuildProduct, serial: str, name: str) -> None:
        resolved = product.prepared.product
        if resolved.configuration is Configuration.RELEASE and AndroidGradleBuild.names(product.prepared, AndroidGradleBuild.DELIVERED_PACKS):
            bundle = AndroidGradleBuild.bundle(product.prepared)
            AndroidBundleInstall(self.context).install(bundle, resolved.app.folder, serial, bundle.with_suffix(".apks"))
            return
        self.context.terminal.step(f'Installing the app on "{name}"')
        self.context.process.run(self.bridge.command(serial, "install", "-r", product.path))

    def install_companion(self, product: BuildProduct, phone: str, requested: str | None) -> None:
        """Installs the Wear OS app of a companion on the watch that `--watch` names, or else on the only watch that adb reaches besides the phone, since adb does not report which watch the phone pairs with. A run that reaches no watch leaves the watch app out with a note."""
        resolved = product.prepared.product
        companion = AndroidCompanion.of(resolved)
        if companion is None:
            return
        watches = [serial for serial in self.bridge.devices() if serial != phone and self.bridge.is_watch(serial)]
        if requested and requested not in watches:
            raise UnsupportedTargetError(
                f'The device "{requested}" is no Wear OS watch that adb reaches. Start the watch or its emulator, or name another one with "--watch". {UnsupportedTargetError.DEVICES_HINT}'
            )
        if not requested and len(watches) > 1:
            names = ", ".join(f'"{watch}"' for watch in watches)
            raise UnsupportedTargetError(
                f'Name the watch of the Wear OS app "{companion.name}" with "--watch", because adb reaches {len(watches)} watches: {names}. {UnsupportedTargetError.DEVICES_HINT}'
            )
        if not requested and not watches:
            self.context.terminal.info(
                f'Adb reaches no Wear OS watch, so the watch app "{companion.name}" stays out. Start the watch emulator paired with the phone, or connect the watch, and run the app again.'
            )
            return
        watch = requested or watches[0]
        self.context.terminal.step(f'Installing the watch app "{companion.name}" on "{self.bridge.name(watch)}"')
        self.context.process.run(self.bridge.command(watch, "install", "-r", AndroidCompanion.apk(product.prepared.folders.products, resolved.app.identifier)))

    def start(self, serial: str, package: str, address: str | None, arguments: tuple[str, ...], environment: Mapping[str, str]) -> None:
        """Starts the task of the app with the launcher intent, so the launcher icon brings that task back as it is later, with the address of the development server, the launch arguments and the development environment, as `NAME=value` texts, in its extras. The shell of the device reads the command line, so each extra is quoted for it."""
        extras = ["--es", AndroidLauncher.DEVELOPMENT_EXTRA, shlex.quote(address)] if address is not None else []
        extras += AndroidLauncher.list_extra(AndroidLauncher.ARGUMENTS_EXTRA, arguments)
        extras += AndroidLauncher.list_extra(AndroidLauncher.ENVIRONMENT_EXTRA, tuple(f"{name}={value}" for name, value in environment.items()))
        intent = ["-a", "android.intent.action.MAIN", "-c", "android.intent.category.LAUNCHER", "-n", f"{package}/{AndroidLauncher.ACTIVITY}"]
        self.context.process.run(self.bridge.command(serial, "shell", "am", "start", "-W", *intent, *extras))

    @staticmethod
    def list_extra(name: str, values: tuple[str, ...]) -> list[str]:
        """An extra of the intent with a list of texts, which `am start --esa` reads separated by commas, with every comma of a text escaped, or none for an empty list."""
        if not values:
            return []
        joined = ",".join(value.replace(",", "\\,") for value in values)
        return ["--esa", name, shlex.quote(joined)]

    def stop(self, run: RunningApp, serial: str, package: str) -> None:
        """Ends the app, which may have ended already, and the log that follows it."""
        left = f'The app "{package}" may still run on "{serial}". Stop it with "adb -s {serial} shell am force-stop {package}".'
        self.context.process.settle(self.bridge.command(serial, "shell", "am", "force-stop", package), seconds=AndroidLauncher.ANSWER_SECONDS, left=left)
        if run.process is not None:
            run.process.terminate()

    def watch(self, run: RunningApp, serial: str, package: str, pid: str) -> None:
        """Ends the run once the process of the app is gone, such as when the app quits or crashes, since its log never ends on its own."""
        while not run.quitting.wait(AndroidLauncher.POLL_SECONDS):
            if self.pid(serial, package) != pid:
                self.context.terminal.info("The app stopped.")
                run.quit()
                return
