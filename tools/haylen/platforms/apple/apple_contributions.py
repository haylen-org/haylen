from collections.abc import Mapping
from types import MappingProxyType
from typing import ClassVar

from haylen.core.frozen import Frozen
from haylen.core.tooling_context import ToolingContext
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.merge_mode import MergeMode
from haylen.model.override_section import OverrideSection
from haylen.model.plugin_part import PluginPart
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.xcode_provisioning import XcodeProvisioning
from haylen.toolchains.xcode_tools import XcodeTools


class AppleContributions:
    """The contribution types that plugins give the Apple platforms, the parts of plugins that the Apple backend reads and the sections of `haylen.json` that the Apple backend reads. Paths of contributions are relative to the plugin folder, and a `file` parameter of a plugin names a file of the app instead."""

    PLATFORMS = frozenset({"ios", "catalyst", "tvos", "visionos", "macos"})
    # The platforms whose apps run in scenes of UIKit, which every platform but macOS does.
    SCENE_PLATFORMS = frozenset({"ios", "catalyst", "tvos", "visionos"})
    # The Apple TV has no files that people open with an app.
    FILE_PLATFORMS = frozenset({"ios", "catalyst", "visionos", "macos"})
    # Only an iPhone pairs with an Apple Watch.
    WATCH_PLATFORMS = frozenset({"ios"})
    # App Clips run on iPhones and iPads alone.
    CLIP_PLATFORMS = frozenset({"ios"})
    # How people open an App Clip: through links, or through App Clip Codes, NFC tags and QR codes.
    CLIP_INVOCATIONS = ("digital", "physical")
    # App extensions build for every Apple platform but Mac Catalyst, whose apps take none.
    EXTENSION_PLATFORMS = frozenset({"ios", "tvos", "visionos", "macos"})

    SCENE = "apple.scene"
    SWIFT_PACKAGE = "apple.swiftPackage"
    FRAMEWORK = "apple.framework"
    INFO_PLIST = "apple.infoPlist"
    ENTITLEMENTS = "apple.entitlements"
    PRIVACY = "apple.privacy"
    RESOURCE = "apple.resource"
    BUILD_SCRIPT = "apple.buildScript"
    APP_EXTENSION = "apple.appExtension"
    ASSET_PACKS = "apple.assetPacks"

    # The sections of `haylen.json`: `apple` for every Apple platform and one per platform.
    APPLE_SECTION = "apple"
    PLATFORM_SECTIONS = ("ios", "catalyst", "tvos", "visionos", "macos")

    PATH: ClassVar[dict[str, object]] = {"type": "string", "minLength": 1, "pattern": "^[^/]", "description": "A path relative to the plugin folder."}
    NAMES: ClassVar[dict[str, object]] = {"type": "array", "items": {"type": "string", "minLength": 1}, "uniqueItems": True}
    VALUES: ClassVar[dict[str, object]] = {"type": "object", "additionalProperties": False, "required": ["values"], "properties": {"values": {"type": "object"}}}
    SYSTEM_FRAMEWORK: ClassVar[dict[str, str]] = {
        "type": "string",
        "pattern": "^[A-Za-z0-9_+.-]+\\.(framework|tbd)$",
        "description": "A framework or library of the SDK, such as StoreKit.framework or libz.tbd.",
    }

    @staticmethod
    def schema(required: list[str], properties: Mapping[str, object]) -> Mapping[str, object]:
        return Frozen.freeze({"type": "object", "additionalProperties": False, "required": required, "properties": dict(properties)})

    @staticmethod
    def types() -> Mapping[str, ContributionType]:
        platforms = AppleContributions.PLATFORMS
        path = AppleContributions.PATH
        names = AppleContributions.NAMES
        schema = AppleContributions.schema
        extension = {
            "name": {"type": "string", "pattern": "^[A-Z][A-Za-z0-9]*$", "description": "The name of the target and the product of the extension."},
            "kind": {"enum": ["appExtension", "extensionKit"], "description": "An app extension of NSExtension or an extension of ExtensionKit."},
            "point": {"type": "string", "minLength": 1, "description": "The identifier of the extension point."},
            "sources": path,
            "minimumSystemVersion": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$"},
            "frameworks": {"type": "array", "items": AppleContributions.SYSTEM_FRAMEWORK, "uniqueItems": True},
            "infoPlist": {"type": "object"},
            "entitlements": {"type": "object"},
        }
        script = {
            "name": {"type": "string", "minLength": 1},
            "script": {"type": "string", "minLength": 1},
            "inputFiles": names,
            "outputFiles": names,
            "basedOnDependencyAnalysis": {
                "type": "boolean",
                "description": "Whether the script runs only when its inputs changed or its outputs are missing, true by default. A script that writes no file sets it to false, so it runs on every build.",
            },
        }
        package = {
            "name": {"type": "string", "minLength": 1},
            "url": {"type": "string", "pattern": "^(https://|ssh://|git@)\\S+$"},
            "exactVersion": {"type": "string", "pattern": "^\\d+\\.\\d+\\.\\d+([-+][0-9A-Za-z.-]+)?$"},
            "products": {**names, "minItems": 1},
        }
        kinds = (
            (AppleContributions.FRAMEWORK, schema(["name"], {"name": AppleContributions.SYSTEM_FRAMEWORK}), ("name",), MergeMode.UNIQUE, "A framework or library of the SDK that the app links."),
            (AppleContributions.INFO_PLIST, AppleContributions.VALUES, (), MergeMode.DICTIONARY, "Keys of the Info.plist of the app."),
            (AppleContributions.ENTITLEMENTS, AppleContributions.VALUES, (), MergeMode.DICTIONARY, "Entitlements that the app is signed with."),
            (AppleContributions.PRIVACY, AppleContributions.VALUES, (), MergeMode.DICTIONARY, "Keys of the privacy manifest of the app."),
            (AppleContributions.RESOURCE, schema(["file"], {"file": path}), (), MergeMode.ACCUMULATE, "A file or bundle that the app holds at the root of its resources."),
            (AppleContributions.BUILD_SCRIPT, schema(["name", "script"], script), (), MergeMode.ACCUMULATE, "A shell script that runs after the app builds."),
            (AppleContributions.ASSET_PACKS, schema([], {"prefetch": names}), (), MergeMode.EXCLUSIVE, "The delivery of the named packs of the content as asset packs of Background Assets."),
        )
        types = {
            name: ContributionType(name=name, platforms=platforms, schema=MappingProxyType(dict(schema_of)), identity=identity, merge=merge, description=description)
            for name, schema_of, identity, merge, description in kinds
        }
        # Plugins that share a Swift package at one version link the products that each one needs.
        types[AppleContributions.SWIFT_PACKAGE] = ContributionType(
            name=AppleContributions.SWIFT_PACKAGE,
            platforms=platforms,
            schema=schema(["name", "url", "exactVersion", "products"], package),
            identity=("url",),
            merge=MergeMode.UNIQUE,
            description="A Swift package at one exact version, whose products the app links.",
            joined=("products",),
        )
        types[AppleContributions.APP_EXTENSION] = ContributionType(
            name=AppleContributions.APP_EXTENSION,
            platforms=AppleContributions.EXTENSION_PLATFORMS,
            schema=schema(["name", "kind", "point", "sources"], extension),
            identity=("name",),
            merge=MergeMode.UNIQUE,
            description="An app extension that the app embeds, built from sources of the plugin.",
        )
        class_name = {"type": "string", "pattern": "^[A-Za-z_][A-Za-z0-9_.]*$"}
        scene = {
            "role": {
                "type": "string",
                "pattern": "^[A-Za-z][A-Za-z0-9]*$",
                "description": "The role of the scene session, such as CPTemplateApplicationSceneSessionRoleApplication for the car display of CarPlay.",
            },
            "delegateClass": {**class_name, "description": "The Objective-C runtime name of the class of the plugin that delegates the scene."},
            "sceneClass": {**class_name, "description": "The class of the scene of the system, such as CPTemplateApplicationScene."},
        }
        # One plugin owns each role, and the engine owns the roles of its own scenes, which the Apple project refuses.
        types[AppleContributions.SCENE] = ContributionType(
            name=AppleContributions.SCENE,
            platforms=AppleContributions.SCENE_PLATFORMS,
            schema=schema(["role", "delegateClass", "sceneClass"], scene),
            identity=("role",),
            merge=MergeMode.EXCLUSIVE,
            description="A scene of a role of the system that the plugin runs with its own delegate, which joins the scene manifest of the Info.plist.",
        )
        types[CoreContributions.URL_SCHEME] = CoreContributions.url_scheme(platforms, "joins the URL types of the Info.plist")
        types[CoreContributions.FILE_TYPE] = CoreContributions.file_type(AppleContributions.FILE_PLATFORMS, "joins the document types and the type declarations of the Info.plist")
        watch = {
            "sources": {**CoreContributions.RELATIVE, "description": "The folder of the SwiftUI sources of the watch app, relative to the plugin folder."},
            "minimumSystemVersion": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$", "description": 'The oldest watchOS that the watch app runs on, such as "10.0".'},
            "widgets": {
                **CoreContributions.RELATIVE,
                "description": "The folder of the sources of the WidgetKit extension of the watch, its complications and the widgets of its Smart Stack, relative to the plugin folder.",
            },
            "frameworks": {"type": "array", "items": AppleContributions.SYSTEM_FRAMEWORK, "uniqueItems": True},
            "infoPlist": {"type": "object", "description": "Keys of the Info.plist of the watch app."},
            "entitlements": {"type": "object", "description": "Entitlements that the watch app and its widgets are signed with, besides the app groups of the app."},
            "widgetsInfoPlist": {"type": "object", "description": "Keys of the Info.plist of the WidgetKit extension of the watch."},
        }
        types[CoreContributions.COMPANION_APP] = CoreContributions.companion_app(AppleContributions.WATCH_PLATFORMS, watch, ("sources", "minimumSystemVersion"), "watchOS")
        clip = {
            "invocations": {
                "type": "array",
                "minItems": 1,
                "uniqueItems": True,
                "items": {"enum": list(AppleContributions.CLIP_INVOCATIONS)},
                "description": 'How people open the App Clip: "digital" for links in Safari, Messages, Maps and other apps, and "physical" for App Clip Codes, NFC tags and QR codes.',
            },
            "minimumSystemVersion": {
                "type": "string",
                "pattern": "^\\d+(\\.\\d+){0,2}$",
                "description": 'The oldest iOS that the App Clip runs on, such as "17.0", which is never older than the one of the app.',
            },
            "infoPlist": {"type": "object", "description": 'Keys of the Info.plist of the App Clip, such as the keys of "NSAppClip".'},
            "entitlements": {"type": "object", "description": "Entitlements that the App Clip is signed with, besides the app groups of the app and its parent app, such as its associated domains."},
        }
        types[CoreContributions.APP_VARIANT] = CoreContributions.app_variant(AppleContributions.CLIP_PLATFORMS, clip, ("invocations",), "The App Clip of an iPhone and iPad app")
        types[CoreContributions.TOOLCHAIN_REQUIREMENT] = CoreContributions.toolchain_requirement(platforms, {"xcode": "Xcode"})
        # The system starts the executable of the bundle, so Apple apps take no launcher, and only a Mac app runs helper executables of its own.
        product = CoreContributions.product_types(platforms, "the app embeds and signs when it is dynamic and links when it is static")
        types |= {name: product[name] for name in (CoreContributions.PRODUCT_LIBRARY, CoreContributions.PRODUCT_FILE, CoreContributions.LICENSE)}
        helpers = CoreContributions.product_types(frozenset({"macos"}), "the app keeps in its folder Contents/Helpers, signed with its hardened runtime")
        types[CoreContributions.HELPER_EXECUTABLE] = helpers[CoreContributions.HELPER_EXECUTABLE]
        return MappingProxyType(types)

    @staticmethod
    def toolchain(context: ToolingContext) -> dict[str, ToolchainRequirements.Tool]:
        """The tools of the build that plugins name in their `toolchainRequirement`: the Xcode of this Mac."""
        advice = f"Install a newer Xcode. {XcodeTools.XCODE_HINT}"
        return {"xcode": ToolchainRequirements.Tool("Xcode", lambda: XcodeTools.xcode(context.process).version, False, advice)}

    @staticmethod
    def parts() -> Mapping[str, frozenset[str]]:
        """The parts of plugins that the Apple backend reads: the Apple part and the engine part, which the app links in, on every Apple platform."""
        return MappingProxyType({PluginPart.APPLE: AppleContributions.PLATFORMS, PluginPart.ENGINE: AppleContributions.PLATFORMS})

    @staticmethod
    def sections() -> Mapping[str, OverrideSection]:
        settings = {
            "type": "object",
            "additionalProperties": {"anyOf": [{"type": ["string", "number", "boolean"]}, {"type": "array", "items": {"type": "string"}}]},
            "description": "Xcode build settings of the app target in every configuration, which win over the ones of the backend. A setting that another owner settles, such as the architectures, the oldest system version, the devices or the identity of the app, takes only the value of that owner, and the flags of OTHER_CFLAGS and OTHER_LDFLAGS and the conditions of SWIFT_ACTIVE_COMPILATION_CONDITIONS join those of the backend and the SDK.",
        }
        apple = {
            "type": "object",
            "additionalProperties": False,
            "properties": {
                "team": {"type": "string", "pattern": "^[A-Z0-9]{10}$", "description": "The development team that signs the apps of devices."},
                "provisioning": {
                    "enum": list(XcodeProvisioning.CHOICES),
                    "description": "Whether Xcode may create and renew profiles, app identifiers and certificates in the account of the team as it signs, `update`, or signs only with what this Mac has, `existing`.",
                },
                "buildSettings": settings,
                "privacy": {"type": "object", "description": "Keys of the privacy manifest of the app."},
            },
        }
        platform = {
            "type": "object",
            "additionalProperties": False,
            "properties": {"infoPlist": {"type": "object"}, "entitlements": {"type": "object"}},
        }
        sections = {
            AppleContributions.APPLE_SECTION: OverrideSection(
                name=AppleContributions.APPLE_SECTION,
                platforms=AppleContributions.PLATFORMS,
                schema=Frozen.freeze(apple),
                contribution_keys=MappingProxyType({"privacy": AppleContributions.PRIVACY}),
                description="The team, build settings and privacy declarations of the apps of every Apple platform.",
            )
        }
        for name in AppleContributions.PLATFORM_SECTIONS:
            schema = platform
            description = f'The Info.plist keys and entitlements of the "{name}" app.'
            if name == IosDevices.SECTION:
                schema = {**platform, "properties": {**platform["properties"], IosDevices.KEY: IosDevices.SCHEMA}}
                description = 'The devices, Info.plist keys and entitlements of the "ios" app.'
            sections[name] = OverrideSection(
                name=name,
                platforms=frozenset({name}),
                schema=Frozen.freeze(schema),
                contribution_keys=MappingProxyType({"infoPlist": AppleContributions.INFO_PLIST, "entitlements": AppleContributions.ENTITLEMENTS}),
                description=description,
            )
        return MappingProxyType(sections)
