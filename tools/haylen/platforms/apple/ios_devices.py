from typing import ClassVar

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.app_manifest import AppManifest
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.toolchains.apple_simulators import AppleSimulators


class IosDevices:
    """The devices that an iOS app runs on, iPhones, iPads or both, which "platforms.ios.devices" of `haylen.json` names and which are both when it is missing. They give the Xcode project its device family, the Info.plist the orientations of each device and `haylen app run` the simulators and devices it takes. The Mac Catalyst app is the iPad app on a Mac, so it needs iPads among them."""

    SECTION = "ios"
    KEY = "devices"
    DEFAULT = AppleSimulators.KINDS
    # The values of `TARGETED_DEVICE_FAMILY` that name each device.
    FAMILIES: ClassVar[dict[str, str]] = {AppleSimulators.IPHONE: "1", AppleSimulators.IPAD: "2"}
    SCHEMA: ClassVar[dict[str, object]] = {
        "type": "array",
        "items": {"enum": list(DEFAULT)},
        "minItems": 1,
        "uniqueItems": True,
        "default": list(DEFAULT),
        "description": 'The devices that the iOS app runs on, "iphone", "ipad" or both, both by default. An app for iPhones alone also runs on iPads in the iPhone compatibility mode of iPadOS, and the Mac Catalyst app needs "ipad".',
    }

    @staticmethod
    def of(app: AppManifest) -> tuple[str, ...]:
        """The devices of the app in a fixed order, whatever order `haylen.json` names them in."""
        named = app.platforms.get(IosDevices.SECTION, {}).get(IosDevices.KEY, IosDevices.DEFAULT)
        return tuple(device for device in IosDevices.DEFAULT if device in named)

    @staticmethod
    def check(app: AppManifest, target: XcodeTarget) -> None:
        """Fails for a target that the devices of the app contradict, which is the Mac Catalyst app of an app without iPads."""
        if target.name == "catalyst" and AppleSimulators.IPAD not in IosDevices.of(app):
            raise UnsupportedTargetError(
                f'The Mac Catalyst app is the iPad app on a Mac, and "platforms.ios.devices" of `{app.origin}` names iPhones alone. Add "ipad" to it to build the app for Mac Catalyst.',
                origin=app.origin,
            )

    @staticmethod
    def device_family(app: AppManifest, target: XcodeTarget) -> str:
        """The value of `TARGETED_DEVICE_FAMILY` of a target: the devices of the app on iPhones, iPads and Mac Catalyst, and the family of the target elsewhere."""
        if target.folder != "ios":
            return target.device_family
        return ",".join(IosDevices.FAMILIES[device] for device in IosDevices.of(app))
