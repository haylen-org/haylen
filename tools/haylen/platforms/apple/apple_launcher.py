import contextlib
import json
import re
from collections.abc import Iterator
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.development.development_reach import DevelopmentReach
from haylen.development.running_app import RunningApp
from haylen.model.build_product import BuildProduct
from haylen.model.device import Device
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.platforms.apple.unified_log import UnifiedLog
from haylen.platforms.apple.watch_app import WatchApp
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.toolchains.apple_devices import AppleDevices
from haylen.toolchains.apple_simulators import AppleSimulators


class AppleLauncher:
    """Launches a built Apple app on this Mac, a simulator or a device and follows it until it ends or the developer quits. The engine writes to the standard output of a macOS app and to the unified log elsewhere, which the launcher relays next to the output of the process. A development launch starts the app with the frame capture of Metal, which simulators take through variables that start with `SIMCTL_CHILD_` and devices through the variables of devicectl. The watch app of a companion installs with an iPhone app, on the watch that `--watch` names or else on the watch paired with the simulator or the iPhone."""

    CAPTURE: ClassVar[dict[str, str]] = {"MTL_CAPTURE_ENABLED": "1"}
    # The bound of the end of an app on a simulator.
    TERMINATE_SECONDS = 30
    # A device gives the Mac no stream of its unified log, so the launch asks the process to mirror its records to its error output, which devicectl relays.
    DEVICE_LOG: ClassVar[dict[str, str]] = {"OS_ACTIVITY_DT_MODE": "YES"}
    # A record that the unified log mirrors to the output of a process: its time, the process with its identifiers, the category in brackets and the message.
    DEVICE_RECORD = re.compile(r"\d{4}-\d{2}-\d{2} [\d:.]+[+-]\d{4} .+?\[\d+:\d+\] (?:\[(?P<category>[^\]]*)\] )?(?P<message>.*)")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, product: BuildProduct, launch: LaunchRequest, target: XcodeTarget) -> None:
        bundle = AppBundle(self.context, product.path, target.runs_on_mac)
        if target.runs_on_mac:
            self.run_on_mac(product, launch, target, bundle)
        elif target.simulator:
            self.run_on_simulator(product, launch, target, bundle)
        else:
            self.run_on_device(product, launch, target, bundle)

    def run_on_mac(self, product: BuildProduct, launch: LaunchRequest, target: XcodeTarget, bundle: AppBundle) -> None:
        with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, bundle.package) as run:
            environment = {**run.environment, **AppleLauncher.CAPTURE} if run.developing else None
            command = [bundle.executable, *run.arguments, *run.launch_arguments]
            if target.name == "macos":
                run.show("This Mac")
                run.follow(command, environment=environment)
                return
            with UnifiedLog(self.context, bundle.executable.name, []):
                run.show("This Mac, with Mac Catalyst")
                run.follow(command, environment=environment)

    def run_on_simulator(self, product: BuildProduct, launch: LaunchRequest, target: XcodeTarget, bundle: AppBundle) -> None:
        simulators = AppleSimulators(self.context)
        with simulators.booted(str(target.family), launch.device, IosDevices.of(product.prepared.product.app)) as simulator:
            udid = simulator["udid"]
            self.context.terminal.step(f'Installing the app on the simulator "{simulator["name"]}"')
            simulators.install(simulator, product.path)
            with (
                self.watch_on_simulator(simulators, simulator, product.path, launch.watch),
                RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, bundle.package) as run,
                UnifiedLog(self.context, bundle.executable.name, ["xcrun", "simctl", "spawn", udid]),
            ):
                # The launch hands the app the variables of its own environment whose names carry the prefix "SIMCTL_CHILD_", without it.
                variables = {**run.environment, **AppleLauncher.CAPTURE} if run.developing else {}
                environment = {f"SIMCTL_CHILD_{name}": value for name, value in variables.items()}
                identifier = bundle.identifier
                run.show(f"{simulator['name']}, simulator", lambda: self.terminate(udid, identifier))
                command = ["xcrun", "simctl", "launch", "--console-pty", "--terminate-running-process", udid, identifier, *run.arguments, *run.launch_arguments]
                run.follow(command, line=lambda line: AppleLauncher.simulator_line(identifier, line), environment=environment)

    def run_on_device(self, product: BuildProduct, launch: LaunchRequest, target: XcodeTarget, bundle: AppBundle) -> None:
        device = AppleDevices(self.context).device(launch.device, target.name)
        app = product.prepared.product.app
        if target.folder == "ios" and device.system != AppleDevices.IPAD and IosDevices.of(app) == (AppleSimulators.IPAD,):
            raise UnsupportedTargetError(
                f'The app runs on iPads alone, as "platforms.ios.devices" of `{app.origin}` says, so it does not install on the iPhone "{device.name}". Name an iPad with "--device".',
                origin=app.origin,
            )
        self.context.terminal.step(f'Installing the app on "{device.name}"')
        self.context.process.run(["xcrun", "devicectl", "device", "install", "app", "--device", device.identifier, product.path])
        self.watch_on_device(device, product.path, launch.watch)
        tunnel = AppleDevices(self.context).tunnel_address(device) if launch.development else None
        with RunningApp(self.context, product, launch, DevelopmentReach.TUNNEL, bundle.package, tunnel) as run:
            environment = {**run.environment, **AppleLauncher.DEVICE_LOG, **AppleLauncher.CAPTURE} if run.developing else AppleLauncher.DEVICE_LOG
            variables = ["--environment-variables", json.dumps(environment)]
            # The launch ends the app when it stops, as Ctrl+C does.
            run.show(f"{device.name}, device", lambda: run.process.interrupt())
            command = ["xcrun", "devicectl", "device", "process", "launch", "--console", "--device", device.identifier, *variables, bundle.identifier, *run.arguments, *run.launch_arguments]
            run.follow(command, line=AppleLauncher.device_line)

    @staticmethod
    def watch_app(app: Path) -> Path | None:
        """The watch app that an iPhone app embeds in its folder `Watch`, or None for an app without a companion."""
        return next(iter(sorted((app / WatchApp.FOLDER).glob("*.app"))), None)

    @contextlib.contextmanager
    def watch_on_simulator(self, simulators: AppleSimulators, phone: dict, app: Path, requested: str | None) -> Iterator[None]:
        """Installs the watch app of an iPhone app on the watch simulator paired with the iPhone simulator, which stays booted while the app runs, as `AppleSimulators.use` keeps a simulator. An iPhone simulator that pairs with no watch leaves the watch app out with a note."""
        watch_app = AppleLauncher.watch_app(app)
        if watch_app is None:
            yield
            return
        watch = simulators.paired_watch(phone, requested)
        if watch is None:
            self.context.terminal.info(
                f'The iPhone simulator "{phone["name"]}" pairs with no watch simulator, so the watch app "{watch_app.stem}" stays out. Pair one in the Devices and Simulators window of Xcode.'
            )
            yield
            return
        with simulators.use(watch, AppleDevices.WATCH):
            self.context.terminal.step(f'Installing the watch app "{watch_app.stem}" on the simulator "{watch["name"]}"')
            simulators.install(watch, watch_app)
            yield

    def watch_on_device(self, phone: Device, app: Path, requested: str | None) -> None:
        """Installs the watch app of an iPhone app on the Apple Watch paired with the iPhone, as Xcode does, since watchOS installs it on its own only when the person turned on the automatic installs of apps. An iPhone that pairs with no watch that this Mac reaches leaves the watch app out with a note."""
        watch_app = AppleLauncher.watch_app(app)
        if watch_app is None:
            return
        devices = AppleDevices(self.context)
        watch = devices.paired_watch(phone, requested)
        if watch is None:
            self.context.terminal.info(
                f'"{phone.name}" pairs with no Apple Watch that this Mac reaches, so the watch app "{watch_app.stem}" stays out. Pair the watch in the Watch app of the iPhone and turn on its developer mode.'
            )
            return
        self.context.terminal.step(f'Installing the watch app "{watch_app.stem}" on "{watch.name}"')
        self.context.process.run(["xcrun", "devicectl", "device", "install", "app", "--device", watch.identifier, watch_app])

    def terminate(self, udid: str, identifier: str) -> None:
        """Ends the app on a simulator, where an app that already ended is no failure."""
        self.context.process.attempt(["xcrun", "simctl", "terminate", udid, identifier], seconds=AppleLauncher.TERMINATE_SECONDS)

    @staticmethod
    def simulator_line(identifier: str, line: str) -> str | None:
        """Leaves out the lines that the launcher of a simulator adds to the output of the app: the process it started and the signal that ended it."""
        if re.fullmatch(rf"{re.escape(identifier)}: \d+", line.strip()) or line.startswith("Child process terminated with signal"):
            return None
        return line

    @staticmethod
    def device_line(line: str) -> str | None:
        """Keeps the message of each record that the engine wrote to the unified log of a device, and leaves out the other records that the process mirrors to its output, such as those of UIKit. Lines that are not records of the unified log, such as those of devicectl and the rest of a record of many lines, stay as they are."""
        record = AppleLauncher.DEVICE_RECORD.fullmatch(line.rstrip("\r\n"))
        if record is None:
            return line
        if record["category"] != UnifiedLog.CATEGORY:
            return None
        return record["message"]
