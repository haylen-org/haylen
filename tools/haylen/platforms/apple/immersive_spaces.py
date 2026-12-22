from typing import ClassVar

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.version import Version
from haylen.model.app_manifest import AppManifest
from haylen.platforms.apple.xcode_target import XcodeTarget


class ImmersiveSpaces:
    """The immersive spaces of a visionOS app, the SwiftUI scenes that show its immersive sessions of XR through the compositor of the system. The Swift helpers of the SDK hold the class `HaylenImmersiveSpace`, which compiles a space for each immersive mode that "xr.modes" of `haylen.json` names through a condition of the Swift compiler, and a visionOS app with any of them runs from visionOS 26, whose scenes host the immersive spaces of a UIKit app."""

    PLATFORM = "visionos"
    # The condition of the Swift compiler that compiles the space of each immersive mode.
    CONDITIONS: ClassVar[dict[str, str]] = {"immersiveVr": "HAYLEN_XR_IMMERSIVE_VR", "immersiveAr": "HAYLEN_XR_IMMERSIVE_AR"}
    MINIMUM = "26.0"

    @staticmethod
    def conditions(app: AppManifest, target: XcodeTarget) -> tuple[str, ...]:
        """The conditions of the Swift compiler of the spaces of the app on a target, in a fixed order, which only visionOS has."""
        if target.platform != ImmersiveSpaces.PLATFORM:
            return ()
        modes = app.section("xr").get("modes", ())
        return tuple(condition for mode, condition in ImmersiveSpaces.CONDITIONS.items() if mode in modes)

    @staticmethod
    def check(app: AppManifest, target: XcodeTarget) -> None:
        """Fails for a visionOS app with immersive spaces whose oldest system version is older than visionOS 26, so the spaces never move the audience of the app on their own."""
        if not ImmersiveSpaces.conditions(app, target):
            return
        own = app.platforms.get(ImmersiveSpaces.PLATFORM, {}).get("minimumSystemVersion")
        if own is None or Version.parse(str(own)) < Version.parse(ImmersiveSpaces.MINIMUM):
            raise UnsupportedTargetError(
                f'The immersive modes of "xr.modes" of `{app.origin}` run on visionOS {ImmersiveSpaces.MINIMUM} and newer. Set "platforms.visionos.minimumSystemVersion" to "{ImmersiveSpaces.MINIMUM}" or newer, or leave the immersive modes out of the app.',
                origin=app.origin,
            )
