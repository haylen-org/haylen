from typing import ClassVar

from haylen.model.app_category import AppCategory
from haylen.model.app_languages import AppLanguages
from haylen.model.app_manifest import AppManifest
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.toolchains.apple_simulators import AppleSimulators


class InfoPlistKeys:
    """The keys that the engine gives the Info.plist of an app from `haylen.json`: the languages of `localization`, the one that its texts fall back to as its own, on macOS and Mac Catalyst the copyright notice, on iPhones the orientations of `orientation`, which the system launches the app in, and on iPads every orientation, for each device of "platforms.ios.devices", the refresh rates above 60 hertz that iPhones allow only with `CADisableMinimumFrameDurationOnPhone` and the status bar the app launches with, on macOS whether the app shows in the Dock, and on macOS and Mac Catalyst the category of the Mac App Store and the Finder from `category`, which an app without one leaves out."""

    # The keys of the template that hold their values: the identity and versions of the app from `haylen.json`, the scenes that the engine runs in, the launch screen, which the App Store requires from iOS 27, the application class of macOS and the oldest system version, which "minimumSystemVersion" settles. The other keys of the template are defaults that the plugins and the app replace.
    FIXED = frozenset(
        {
            "CFBundleExecutable",
            "CFBundleIdentifier",
            "CFBundleInfoDictionaryVersion",
            "CFBundleName",
            "CFBundlePackageType",
            "CFBundleShortVersionString",
            "CFBundleVersion",
            "LSMinimumSystemVersion",
            "NSPrincipalClass",
            "UIApplicationSceneManifest",
            "UILaunchStoryboardName",
        }
    )
    LANDSCAPE = ("UIInterfaceOrientationLandscapeLeft", "UIInterfaceOrientationLandscapeRight")
    PHONE_ORIENTATIONS: ClassVar[dict[str, tuple[str, ...]]] = {"landscape": LANDSCAPE, "portrait": ("UIInterfaceOrientationPortrait",), "any": ("UIInterfaceOrientationPortrait", *LANDSCAPE)}
    # An iPad turns and resizes the window of every app, so its apps declare every orientation, and the engine fits an app of one orientation into a window of the other shape.
    PAD_ORIENTATIONS = ("UIInterfaceOrientationPortrait", "UIInterfaceOrientationPortraitUpsideDown", *LANDSCAPE)
    STATUS_BAR_STYLES: ClassVar[dict[str, str]] = {"auto": "UIStatusBarStyleDefault", "light": "UIStatusBarStyleLightContent", "dark": "UIStatusBarStyleDarkContent"}
    CATEGORIES: ClassVar[dict[AppCategory, str]] = {
        AppCategory.GAME: "public.app-category.games",
        AppCategory.ENTERTAINMENT: "public.app-category.entertainment",
        AppCategory.EDUCATION: "public.app-category.education",
        AppCategory.PRODUCTIVITY: "public.app-category.productivity",
        AppCategory.UTILITY: "public.app-category.utilities",
        AppCategory.GRAPHICS: "public.app-category.graphics-design",
        AppCategory.MUSIC: "public.app-category.music",
        AppCategory.VIDEO: "public.app-category.video",
        AppCategory.SOCIAL: "public.app-category.social-networking",
        AppCategory.DEVELOPER: "public.app-category.developer-tools",
    }

    @staticmethod
    def of(app: AppManifest, target: XcodeTarget) -> dict[str, object]:
        window = app.section("window")
        keys: dict[str, object] = {}
        languages = AppLanguages.of(app)
        if languages:
            keys["CFBundleDevelopmentRegion"] = languages[0]
            keys["CFBundleLocalizations"] = list(languages)
        # The panel "About" of the menu of a Mac app shows the notice.
        if target.runs_on_mac:
            keys["NSHumanReadableCopyright"] = app.copyright
        if target.runs_on_mac and app.category is not None:
            keys["LSApplicationCategoryType"] = InfoPlistKeys.CATEGORIES[app.category]
        if target.folder == "macos":
            if not window.get("showInTaskbar", True):
                keys["LSUIElement"] = True
            return keys

        if target.folder == "ios":
            status_bar = str(window.get("statusBar", "hidden"))
            orientation = str(app.document.get("orientation", "landscape"))
            devices = IosDevices.of(app)
            # The key without a device names the orientations of every device that no key of its own names, so an app for iPads alone lists theirs in it.
            if AppleSimulators.IPHONE in devices:
                keys["UISupportedInterfaceOrientations"] = list(InfoPlistKeys.PHONE_ORIENTATIONS[orientation])
                if AppleSimulators.IPAD in devices:
                    keys["UISupportedInterfaceOrientations~ipad"] = list(InfoPlistKeys.PAD_ORIENTATIONS)
            else:
                keys["UISupportedInterfaceOrientations"] = list(InfoPlistKeys.PAD_ORIENTATIONS)
            keys["CADisableMinimumFrameDurationOnPhone"] = True
            keys["UIStatusBarHidden"] = status_bar == "hidden"
            if status_bar != "hidden":
                keys["UIStatusBarStyle"] = InfoPlistKeys.STATUS_BAR_STYLES[status_bar]
        return keys
