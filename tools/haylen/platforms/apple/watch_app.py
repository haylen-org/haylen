from collections.abc import Mapping, Sequence
from pathlib import Path

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.frozen import Frozen
from haylen.model.app_manifest import AppManifest
from haylen.model.merged_contribution import MergedContribution
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.platforms.apple.property_lists import PropertyLists
from haylen.toolchains.apple_simulators import AppleSimulators


class WatchApp:
    """The watch app that the `companionApp` contribution of a plugin brings to an iPhone app, which watchOS runs without the engine, since its SDK lacks Metal, Game Controller and AudioToolbox. Its XcodeGen target builds the SwiftUI sources of the plugin into a watchOS app with the identity of the app, the bundle identifier of the app followed by `.watchkitapp`, the version and build of the app, the app groups of `storage.appGroups` among its entitlements and the oldest watchOS that the contribution names, and the iPhone app embeds it in its folder `Watch`. Its optional WidgetKit extension, which shows the complications and the widgets of the Smart Stack, builds with the bundle identifier of the watch app followed by `.widgets`, and the watch app embeds it."""

    SUFFIX = "watchkitapp"
    WIDGETS = "Widgets"
    WIDGET_POINT = "com.apple.widgetkit-extension"
    # The folder of the iPhone app that holds the watch app, which xcodebuild fills from the phase "Embed Watch Content".
    FOLDER = "Watch"
    BUNDLE: Mapping[str, str] = Frozen.freeze(
        {
            "CFBundleDevelopmentRegion": "$(DEVELOPMENT_LANGUAGE)",
            "CFBundleDisplayName": "$(HAYLEN_DISPLAY_NAME)",
            "CFBundleExecutable": "$(EXECUTABLE_NAME)",
            "CFBundleIdentifier": "$(PRODUCT_BUNDLE_IDENTIFIER)",
            "CFBundleInfoDictionaryVersion": "6.0",
            "CFBundleName": "$(PRODUCT_NAME)",
            "CFBundlePackageType": "$(PRODUCT_BUNDLE_PACKAGE_TYPE)",
            "CFBundleShortVersionString": "$(MARKETING_VERSION)",
            "CFBundleVersion": "$(CURRENT_PROJECT_VERSION)",
        }
    )

    def __init__(self, tree: GeneratedTree, contribution: MergedContribution, app: AppManifest, groups: Sequence[tuple[str, Mapping[str, object]]], signing: Mapping[str, str], config: str) -> None:
        self.tree = tree
        self.contribution = contribution
        self.fields = Frozen.thaw(contribution.fields)
        self.app = app
        self.groups = groups
        self.signing = signing
        self.config = config
        self.name = str(self.fields["name"])

    @staticmethod
    def embedded(app: Path) -> Path | None:
        """The watch app that a built iPhone app embeds in its folder `Watch`, or None for an app without a companion."""
        return next(iter(sorted((app / WatchApp.FOLDER).glob("*.app"))), None)

    @staticmethod
    def bundle_identifier(app: AppManifest) -> str:
        return f"{app.identifier}.{WatchApp.SUFFIX}"

    def targets(self) -> dict[str, dict]:
        """Writes the Info.plist and the entitlements of the watch app and of its widgets into `companions/<name>/` and returns their XcodeGen targets by name, the watch app first."""
        if AppleSimulators.IPHONE not in IosDevices.of(self.app):
            raise InvalidContributionError(
                f'The plugin "{self.contribution.owners[0]}" brings a watch app, while "platforms.ios.devices" of `{self.app.origin}` names iPads alone, which pair with no watch. Add "iphone" to it, or leave the plugin out.',
                origin=self.contribution.origins[0],
            )
        folder = f"companions/{self.name}"
        info = {**WatchApp.BUNDLE, "WKApplication": True, "WKCompanionAppBundleIdentifier": "$(HAYLEN_BUNDLE_IDENTIFIER)"}
        given = (f'the plugin "{self.contribution.owners[0]}"', self.fields.get("infoPlist", {}))
        joined = PropertyLists.join([("the watch app", info), given], f'the Info.plist of "{self.name}"')
        settings = self.settings(folder, self.name, f"$(HAYLEN_BUNDLE_IDENTIFIER).{WatchApp.SUFFIX}", joined)
        entitlements = PropertyLists.join([*self.groups, (f'the plugin "{self.contribution.owners[0]}"', self.fields.get("entitlements", {}))], f'the entitlements of "{self.name}"')
        if entitlements:
            self.tree.write_bytes(f"{folder}/{self.name}.entitlements", PropertyLists.dumps(entitlements))
            settings["CODE_SIGN_ENTITLEMENTS"] = str(self.tree.root / folder / f"{self.name}.entitlements")

        watch = self.target(self.name, str(self.fields["sources"]), "application", settings)
        watch["dependencies"] = [{"sdk": framework} for framework in self.fields.get("frameworks", [])]
        targets = {self.name: watch}
        if "widgets" in self.fields:
            widgets = f"{self.name}{WatchApp.WIDGETS}"
            extension = {**WatchApp.BUNDLE, "NSExtension": {"NSExtensionPointIdentifier": WatchApp.WIDGET_POINT}}
            identifier = f"$(HAYLEN_BUNDLE_IDENTIFIER).{WatchApp.SUFFIX}.{WatchApp.WIDGETS.lower()}"
            settings = self.settings(f"{folder}/{WatchApp.WIDGETS}", widgets, identifier, extension)
            targets[widgets] = self.target(widgets, str(self.fields["widgets"]), "app-extension", settings)
            watch["dependencies"].append({"target": widgets, "embed": True})
        return targets

    def settings(self, folder: str, product: str, identifier: str, info: Mapping[str, object]) -> dict[str, object]:
        """Writes the Info.plist of a target of the watch into its folder and returns the build settings of the target."""
        self.tree.write_bytes(f"{folder}/Info.plist", PropertyLists.dumps(info))
        return {
            "PRODUCT_NAME": product,
            "PRODUCT_BUNDLE_IDENTIFIER": identifier,
            "INFOPLIST_FILE": str(self.tree.root / folder / "Info.plist"),
            "GENERATE_INFOPLIST_FILE": "NO",
            "SWIFT_OBJC_BRIDGING_HEADER": "",
            "SKIP_INSTALL": "YES",
            **self.signing,
        }

    def target(self, name: str, sources: str, kind: str, settings: Mapping[str, object]) -> dict:
        return {
            "type": kind,
            "platform": "watchOS",
            "deploymentTarget": str(self.fields["minimumSystemVersion"]),
            "configFiles": {"Debug": self.config, "Release": self.config},
            "sources": [{"path": str(self.contribution.folders[0] / sources), "name": name, "group": "companions", "type": "syncedFolder"}],
            "settings": {"base": dict(settings)},
        }
