import json
import re
import tempfile
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.device import Device
from haylen.model.device_group import DeviceGroup
from haylen.toolchains.apple_simulators import AppleSimulators


class AppleDevices:
    """The simulators of iOS, tvOS and visionOS that Xcode has on this Mac and the iPhones, iPads, Apple TVs and Apple Vision Pros paired with it, by the identifier that `--device` takes. The watch simulators that pair with an iPhone simulator and the Apple Watches paired with an iPhone of this Mac show too, with no target of their own, since the watch app of a companion installs with the iPhone app."""

    # The simulator target of each family of simulator runtimes and the device target of each platform that devicectl reports.
    SIMULATOR_TARGETS: ClassVar[dict[str, str]] = {"iOS": "ios-simulator", "tvOS": "tvos-simulator", "xrOS": "visionos-simulator"}
    DEVICE_TARGETS: ClassVar[dict[str, str]] = {"iOS": "ios", "tvOS": "tvos", "visionOS": "visionos"}
    # The system that people know each family of simulator runtimes by, and the one of an iPad, which runs iPadOS from the iOS runtime and the iOS platform.
    SYSTEMS: ClassVar[dict[str, str]] = {"iOS": "iOS", "tvOS": "tvOS", "xrOS": "visionOS", "visionOS": "visionOS"}
    IPAD = "iPadOS"
    WATCH = "watchOS"
    # The field of the properties of an iPhone that lists the watches paired with it.
    PAIRING = "companionDevicePairingInfo"
    # The groups of `haylen devices` that the devices of Apple platforms show in.
    GROUPS = (
        DeviceGroup(title="iOS and iPadOS", systems=("iOS", IPAD)),
        DeviceGroup(title="tvOS", systems=("tvOS",)),
        DeviceGroup(title="visionOS", systems=("visionOS",)),
        DeviceGroup(title=WATCH, systems=(WATCH,)),
    )
    # The bound of the uninstall of an app and of the copy of a folder of an app from a device.
    UNINSTALL_SECONDS = 120
    COPY_SECONDS = 300
    # A runtime of simulators names its family and version, such as "iOS-27-2", and a runtime of one device type adds the type after them.
    RUNTIME = re.compile(r"SimRuntime\.([A-Za-z]+)-(\d+(?:-\d+)*)")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def all(self) -> tuple[Device, ...]:
        return (*self.simulators(), *self.physical())

    def simulators(self) -> list[Device]:
        listing = json.loads(self.context.process.capture(["xcrun", "simctl", "list", "devices", "available", "--json"]))["devices"]
        paired = self.paired_watches()
        found = []
        for runtime, entries in listing.items():
            match = AppleDevices.RUNTIME.search(runtime)
            if match is None:
                continue
            version = match[2].replace("-", ".")
            if match[1] == AppleDevices.WATCH:
                watches = [entry for entry in entries if entry["udid"] in paired]
                found += [
                    Device(identifier=entry["udid"], name=entry["name"], kind="simulator", system=AppleDevices.WATCH, version=version, state=entry["state"].lower(), targets=()) for entry in watches
                ]
                continue
            if match[1] not in AppleDevices.SIMULATOR_TARGETS:
                continue
            target = AppleDevices.SIMULATOR_TARGETS[match[1]]
            for entry in entries:
                system = AppleDevices.system(match[1], AppleSimulators.device_kind(entry) == AppleSimulators.IPAD)
                found.append(Device(identifier=entry["udid"], name=entry["name"], kind="simulator", system=system, version=version, state=entry["state"].lower(), targets=(target,)))
        return found

    def paired_watches(self) -> set[str]:
        """The identifiers of the watch simulators that pair with an iPhone simulator."""
        pairs = json.loads(self.context.process.capture(["xcrun", "simctl", "list", "pairs", "--json"]))["pairs"]
        return {pair["watch"]["udid"] for pair in pairs.values()}

    @staticmethod
    def system(family: str, ipad: bool) -> str:
        return AppleDevices.IPAD if ipad else AppleDevices.SYSTEMS[family]

    def physical(self) -> list[Device]:
        """The devices paired with this Mac, as devicectl reports them in its JSON file."""
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder) / "devices.json"
            self.context.process.capture(["xcrun", "devicectl", "list", "devices", "--quiet", "--omit-deprecated-fields-in-json", "--json-output", output])
            devices = json.loads(output.read_text(encoding="utf-8"))["result"]["devices"]
        found = []
        for device in devices:
            properties = device["properties"]
            hardware = properties["hardware"]
            platform = hardware.get("osPlatform")
            if hardware.get("fidelity") != "physical" or (platform not in AppleDevices.DEVICE_TARGETS and platform != AppleDevices.WATCH):
                continue
            state = properties.get("connection", {}).get("state", "unavailable")
            system = AppleDevices.WATCH if platform == AppleDevices.WATCH else AppleDevices.system(platform, hardware.get("productFamily") == "iPad")
            version = properties.get("software", {}).get("osVersionNumber", {}).get("stringValue", "")
            found.append(
                Device(
                    identifier=hardware["udid"],
                    name=properties["state"]["name"],
                    kind="device",
                    system=system,
                    version=version,
                    state=state,
                    targets=(AppleDevices.DEVICE_TARGETS[platform],) if platform in AppleDevices.DEVICE_TARGETS else (),
                )
            )
        return found

    def tunnel_address(self, device: Device) -> str:
        """The address of a device on the CoreDevice tunnel that devicectl keeps to it while it reaches the device, over a cable or the network, as its JSON file reports. The development server reaches an app on the device through it, since an app accepts and opens connections on that tunnel without the local network permission of iOS."""
        address = self.details(device).get("properties", {}).get("connection", {}).get("tunnelIPAddressString")
        if not address:
            raise UnsupportedTargetError(
                f'The device "{device.name}" has no tunnel to this Mac, through which the development server reaches the app. Unlock the device and connect it by cable or on the same network, so devicectl reaches it, and run the app again.'
            )
        return str(address)

    def details(self, device: Device) -> dict:
        """What devicectl reports about a device in its JSON file."""
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder) / "device.json"
            self.context.process.capture(["xcrun", "devicectl", "device", "info", "details", "--device", device.identifier, "--quiet", "--omit-deprecated-fields-in-json", "--json-output", output])
            return json.loads(output.read_text(encoding="utf-8"))["result"]

    def paired_watch(self, phone: Device, requested: str | None) -> Device | None:
        """The Apple Watch that a run installs the watch app of an iPhone app on: the one that `--watch` names by its name or identifier among the watches paired with the iPhone, or else the active watch of the iPhone, or None when the iPhone pairs with no watch that this Mac reaches. The pairs of an iPhone are the field `companionDevicePairingInfo` of a group of its properties, each with the identifier of its watch and whether the iPhone talks to it now."""
        groups = self.details(phone).get("properties", {}).values()
        pairing = next((group[AppleDevices.PAIRING] for group in groups if isinstance(group, dict) and AppleDevices.PAIRING in group), {})
        pairs = {AppleDevices.paired_identifier(pair["device"]): pair.get("active", False) for pair in pairing.get("pairs", [])}
        watches = [device for device in self.physical() if device.system == AppleDevices.WATCH and device.identifier in pairs]
        if requested:
            named = [watch for watch in watches if requested in (watch.identifier, watch.name)]
            if not named:
                raise UnsupportedTargetError(
                    f'No Apple Watch paired with "{phone.name}" has the name or identifier "{requested}". Name a paired one with "--watch". {UnsupportedTargetError.DEVICES_HINT}'
                )
            return named[0]
        return next((watch for watch in watches if pairs[watch.identifier]), None)

    @staticmethod
    def paired_identifier(device: str | dict) -> str:
        """The identifier of the watch of a pair, which devicectl writes as the text of the identifier or as an object that holds it under `udid`."""
        return device if isinstance(device, str) else str(device["udid"])

    def copy_from_app(self, device: str, identifier: str, source: str, destination: Path) -> None:
        """Copies a folder of the container of an app on a device into a folder of this machine as a run ends. A folder that the app has not written, such as that of an app that crashed first, leaves nothing to copy, which devicectl answers with a failure. The copy never raises, so it never hides how the run ended, and it warns when devicectl does not answer."""
        command = ["xcrun", "devicectl", "device", "copy", "from", "--device", device, "--domain-type", "appDataContainer", "--domain-identifier", identifier]
        try:
            self.context.process.attempt([*command, "--source", source, "--destination", destination], seconds=AppleDevices.COPY_SECONDS)
        except HaylenError as error:
            self.context.terminal.warning(error.message, f'The files of "{source}" of the app "{identifier}" on the device were not copied into `{Repository.shown(destination)}`.')

    def uninstall(self, device: str, identifier: str) -> None:
        """Uninstalls an app that a run installed on a device as the run ends, and warns with what to do when the app stays."""
        command = ["xcrun", "devicectl", "device", "uninstall", "app", "--device", device, identifier]
        left = f'The app "{identifier}" stays installed on the device "{device}". Uninstall it with "{" ".join(command)}".'
        self.context.process.settle(command, seconds=AppleDevices.UNINSTALL_SECONDS, left=left)

    def device(self, requested: str | None, target: str) -> Device:
        """The paired device of a target that `--device` names by its identifier or its name."""
        if not requested:
            raise UnsupportedTargetError(f'Name the device of "{target}" with "--device". {UnsupportedTargetError.DEVICES_HINT}')
        for device in self.physical():
            if requested in (device.identifier, device.name) and target in device.targets:
                return device
        raise UnsupportedTargetError(f'No device of "{target}" paired with this Mac has the name or identifier "{requested}". {UnsupportedTargetError.DEVICES_HINT}')
