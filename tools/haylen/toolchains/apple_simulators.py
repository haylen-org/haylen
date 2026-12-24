import contextlib
import json
import math
from collections.abc import Iterator
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.simulator_diagnostics import SimulatorDiagnostics


class AppleSimulators:
    """The simulators of Xcode on this Mac, by the family of their runtime (`iOS`, `tvOS`, `xrOS` or `watchOS`). The tooling never creates or deletes one, and it shuts down every simulator that it boots."""

    # The platform of each family that "xcodebuild -downloadPlatform" installs the runtime of.
    DOWNLOAD_PLATFORMS: ClassVar[dict[str, str]] = {"iOS": "iOS", "tvOS": "tvOS", "xrOS": "visionOS"}
    # SpringBoard of iOS writes this report to the unified log once its notification center loaded the apps whose notifications it shows. An app that installs before the report never becomes one of them, so its requests for notifications hang or fail, and a busy Mac delays the report for minutes after the boot.
    NOTIFICATION_SOURCES = 'process == "SpringBoard" AND subsystem == "com.apple.UserNotifications" AND eventMessage CONTAINS "notificationSourcesDidInstall" AND eventMessage CONTAINS "initialLoad=1"'
    NOTIFICATION_SECONDS = 900
    POLL_SECONDS = 5
    # The kinds of iOS devices by the names of "platforms.ios.devices" of `haylen.json`.
    IPHONE = "iphone"
    IPAD = "ipad"
    KINDS = (IPHONE, IPAD)
    # The family of the Apple TV and the app of its home screen, which a run brings to the front before it ends an app that shows.
    TV = "tvOS"
    TV_HOME_SCREEN = "com.apple.HeadBoard"
    # The state of the pair of an iPhone simulator and a watch simulator that the iPhone simulator talks to, such as "(active, connected)".
    ACTIVE_PAIR = "(active"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def available(self, family: str) -> list[dict]:
        devices = json.loads(self.context.process.capture(["xcrun", "simctl", "list", "devices", "available", "--json"]))["devices"]
        return [device for runtime, entries in devices.items() if f"SimRuntime.{family}-" in runtime for device in entries]

    @staticmethod
    def device_kind(device: dict) -> str:
        """Whether an iOS simulator is an iPhone or an iPad, by the names of "platforms.ios.devices"."""
        return AppleSimulators.IPAD if ".iPad" in device["deviceTypeIdentifier"] else AppleSimulators.IPHONE

    def find(self, family: str, requested: str | None, devices: tuple[str, ...] = KINDS) -> dict:
        """The simulator that `--device` names by its name or identifier, or else a booted one of the family, or else the first of the family. On iOS it takes a simulator of the devices of the app, an iPhone first, and an app for iPhones alone takes an iPad only when no iPhone is installed, since iPadOS runs iPhone apps."""
        candidates = self.available(family)
        ipads_only = devices == (AppleSimulators.IPAD,)
        if requested:
            matches = [device for device in candidates if requested in (device["udid"], device["name"])]
            if not matches:
                raise UnsupportedTargetError(f'No available {family} simulator has the name or identifier "{requested}". {UnsupportedTargetError.DEVICES_HINT}')
            if family == "iOS" and ipads_only and AppleSimulators.device_kind(matches[0]) != AppleSimulators.IPAD:
                raise UnsupportedTargetError(
                    f'The app runs on iPads alone, as "platforms.ios.devices" of its `haylen.json` says, so it does not install on the iPhone simulator "{matches[0]["name"]}". Name an iPad simulator with "--device". {UnsupportedTargetError.DEVICES_HINT}'
                )
            return matches[0]
        if not candidates:
            raise UnsupportedTargetError(f'No {family} simulator is installed. Install the runtime with "xcodebuild -downloadPlatform {AppleSimulators.DOWNLOAD_PLATFORMS[family]}".')

        booted = [device for device in candidates if device["state"] == "Booted"]
        if family != "iOS":
            return (booted or candidates)[0]
        fitting = [device for device in candidates if AppleSimulators.device_kind(device) in devices]
        if not fitting and ipads_only:
            raise UnsupportedTargetError(
                'The app runs on iPads alone, as "platforms.ios.devices" of its `haylen.json` says, and no iPad simulator is installed. Add one in the Devices and Simulators window of Xcode.'
            )
        first = [device for device in fitting if AppleSimulators.device_kind(device) == devices[0]]
        return ([device for device in booted if device in fitting] or first or candidates)[0]

    def state(self, udid: str) -> str | None:
        """The state of a simulator, such as "Booted" or "Shutdown", or None when the Mac no longer lists it."""
        devices = json.loads(self.context.process.capture(["xcrun", "simctl", "list", "devices", "--json"]))["devices"]
        return next((device["state"] for entries in devices.values() for device in entries if device["udid"] == udid), None)

    @contextlib.contextmanager
    def booted(self, family: str, requested: str | None, devices: tuple[str, ...] = KINDS) -> Iterator[dict]:
        """Yields a simulator of the devices of the app that runs, as `use` does with the simulator that `find` picks."""
        with self.use(self.find(family, requested, devices), family) as simulator:
            yield simulator

    @contextlib.contextmanager
    def use(self, simulator: dict, family: str, diagnostics: Path | None = None) -> Iterator[dict]:
        """Yields a simulator that is booted already, or one that it boots without a window and shuts down afterwards unless it stopped meanwhile, by the state that the Mac lists it in now, since another run may have booted it or shut it down since `find` picked it. An iOS simulator that it boots is ready once its notification center loaded its apps. A run that fails while it boots, waits or runs keeps the diagnostics of the simulator in the folder that `diagnostics` names."""
        booted = self.state(simulator["udid"]) == "Booted"
        kept = SimulatorDiagnostics(self.context, simulator)
        started = self.context.clock.monotonic()
        if not booted:
            self.context.terminal.step(f'Booting the simulator "{simulator["name"]}" without a window')
            # The flag of `bootstatus` that boots a simulator fails on some devices, such as the foldable iPhone, so the simulator boots on its own and `bootstatus` only waits for it.
            self.context.process.run(["xcrun", "simctl", "boot", simulator["udid"]])
        try:
            if not booted:
                self.context.process.run(["xcrun", "simctl", "bootstatus", simulator["udid"]])
                if family == "iOS":
                    self.wait_for_notification_center(simulator, started)
            yield simulator
        except BuildError:
            if diagnostics is not None:
                kept.keep(diagnostics, self.state(simulator["udid"]))
            raise
        finally:
            # A simulator that stopped on its own is not shut down again, so the failure that its stop caused stays the error of the run.
            if not booted and self.state(simulator["udid"]) not in (None, "Shutdown"):
                self.context.process.run(["xcrun", "simctl", "shutdown", simulator["udid"]])

    def paired_watch(self, phone: dict, requested: str | None) -> dict | None:
        """The watch simulator that a run installs the watch app of an iPhone app on: the one that `--watch` names by its name or identifier among the watch simulators paired with the iPhone simulator, or else the watch of the active pair of the iPhone simulator, or None when the iPhone simulator pairs with no watch."""
        pairs = json.loads(self.context.process.capture(["xcrun", "simctl", "list", "pairs", "--json"]))["pairs"].values()
        paired = [pair for pair in pairs if pair["phone"]["udid"] == phone["udid"]]
        if requested:
            named = [pair["watch"] for pair in paired if requested in (pair["watch"]["udid"], pair["watch"]["name"])]
            if not named:
                raise UnsupportedTargetError(
                    f'No watch simulator paired with the iPhone simulator "{phone["name"]}" has the name or identifier "{requested}". Pair the watch in the Devices and Simulators window of Xcode, or name a paired one with "--watch". {UnsupportedTargetError.DEVICES_HINT}'
                )
            return named[0]
        active = [pair["watch"] for pair in paired if pair["state"].startswith(AppleSimulators.ACTIVE_PAIR)]
        return active[0] if active else None

    @staticmethod
    def listed(state: str | None) -> str:
        """How the Mac lists a simulator that stopped, by its state, or None when the Mac no longer lists it."""
        return "the Mac no longer lists it" if state is None else f'the Mac lists it as "{state}"'

    def install(self, simulator: dict, family: str, app: Path) -> None:
        """Installs an app on a simulator that `use` yielded, which ends the app when it runs. The home screen of an Apple TV comes to the front first, since tvOS queues a return to the home screen a moment after the process of the app in front ended, so an app that launches before that return enters the queue ends up behind the home screen, while an app that ends behind the home screen queues none. The simulators of the iPhone, the iPad and the Apple Vision Pro keep an app that launches in front without it. A simulator that stopped meanwhile fails the install with a sentence that names it and its state, instead of the error of the service of the simulators, and it boots no more."""
        if family == AppleSimulators.TV:
            self.show_tv_home_screen(simulator)
        try:
            self.context.process.run(["xcrun", "simctl", "install", simulator["udid"], app])
        except BuildError as error:
            self.require_booted(simulator, "the app installed on it", error)
            raise

    def show_tv_home_screen(self, simulator: dict) -> None:
        """Brings the home screen of an Apple TV simulator to the front, without which an app that launches next could end up behind it."""
        try:
            self.context.process.run(["xcrun", "simctl", "launch", simulator["udid"], AppleSimulators.TV_HOME_SCREEN])
        except BuildError as error:
            self.require_booted(simulator, "its home screen came to the front", error)
            raise BuildError(
                f'The home screen of the simulator "{simulator["name"]}" did not come to the front, so the app that runs there cannot end without hiding the new one. Restart the simulator and run the command again.',
                details=error.details,
            ) from error

    def require_booted(self, simulator: dict, step: str, error: BuildError) -> None:
        """Fails with the state of a simulator that stopped before a step of a run."""
        state = self.state(simulator["udid"])
        if state != "Booted":
            raise BuildError(f'The simulator "{simulator["name"]}" stopped before {step}, and {AppleSimulators.listed(state)}. Run the command again, which boots it again.') from error

    @staticmethod
    def log_command(udid: str, seconds: float) -> list[str]:
        """The command that finds the report of the notification center in the unified log of a simulator over the last whole minutes that cover that many seconds."""
        minutes = math.ceil(seconds / 60) + 1
        return ["xcrun", "simctl", "spawn", udid, "log", "show", "--last", f"{minutes}m", "--style", "compact", "--predicate", AppleSimulators.NOTIFICATION_SOURCES]

    def wait_for_notification_center(self, simulator: dict, started: float) -> None:
        """Waits until the notification center of an iOS simulator that just booted loaded its apps, so the apps that install afterwards become apps that it shows notifications of. A wait that ends before says why, with the state of the simulator."""
        self.context.terminal.step(f'Waiting for the notification center of "{simulator["name"]}"')
        name = simulator["name"]
        deadline = started + AppleSimulators.NOTIFICATION_SECONDS
        while True:
            try:
                report = self.context.process.capture(AppleSimulators.log_command(simulator["udid"], self.context.clock.monotonic() - started))
            except BuildError as error:
                waited = round(self.context.clock.monotonic() - started)
                state = self.state(simulator["udid"])
                if state != "Booted":
                    raise BuildError(
                        f'The simulator "{name}" stopped {waited} seconds after its boot, while the run waited for its notification center, and {AppleSimulators.listed(state)}. Run the command again, which boots it again.',
                        details=error.details,
                    ) from error
                raise BuildError(
                    f'The unified log of the simulator "{name}" could not be read {waited} seconds after its boot, while the run waited for its notification center, and the simulator is "{state}".',
                    details=error.details,
                ) from error
            if "initialLoad=1" in report:
                return
            if self.context.clock.monotonic() > deadline:
                raise BuildError(
                    f'The notification center of the simulator "{name}" did not load its apps within {AppleSimulators.NOTIFICATION_SECONDS // 60} minutes of the boot, so an app that installs now would never show a notification. The simulator is "{self.state(simulator["udid"])}". Restart the simulator and run the command again.'
                )
            self.context.clock.sleep(AppleSimulators.POLL_SECONDS)
