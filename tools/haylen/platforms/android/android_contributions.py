import functools
import tomllib
from collections.abc import Mapping
from types import MappingProxyType
from typing import ClassVar

from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.merge_mode import MergeMode
from haylen.model.override_section import OverrideSection
from haylen.model.plugin_part import PluginPart
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.gradle import Gradle
from haylen.toolchains.java import Java


class AndroidContributions:
    """The contribution types that plugins give the Android project, the parts of plugins that the Android backend reads and the section `platforms.android` of `haylen.json`, with their JSON Schemas."""

    MAVEN_REPOSITORY = "android.mavenRepository"
    GRADLE_PLUGIN = "android.gradlePlugin"
    MANIFEST_PLACEHOLDER = "android.manifestPlaceholder"
    PROJECT_FILE = "android.projectFile"
    ASSET_PACKS = "android.assetPacks"
    MANIFEST = "android.manifest"
    AUTOMOTIVE_USES = "android.automotiveUses"
    PERMISSIONS = "android.permissions"
    DESUGARING = "android.coreLibraryDesugaring"
    # What a car shows of an app, which the descriptor of Android Auto and Android Automotive OS names.
    AUTOMOTIVE_KINDS = ("media", "template", "notification")
    SECTION = "android"
    # The API level that the engine and the template compile against, with its minor level, which the `haylen` library needs at least, and the one that an app targets by default.
    COMPILE_SDK = 37
    COMPILE_SDK_MINOR = 2
    TARGET_SDK = 37
    # The catalog of the Android libraries of the engine, with the versions of the Android Gradle plugin and of Kotlin that every Android project builds with, the generated ones too.
    CATALOG = Repository.ENGINE / "platform" / "android" / "gradle" / "libs.versions.toml"
    TOOLS: ClassVar[dict[str, str]] = {
        "androidGradlePlugin": "the Android Gradle plugin",
        "compileSdk": "the compile SDK",
        "gradle": "Gradle",
        "java": "the JDK",
        "kotlin": "Kotlin",
        "ndk": "the NDK",
    }
    PLATFORMS = frozenset({AndroidPlatform.PLATFORM})

    @staticmethod
    def object_schema(properties: Mapping[str, object], required: tuple[str, ...]) -> dict[str, object]:
        return {"type": "object", "additionalProperties": False, "required": list(required), "properties": dict(properties)}

    @staticmethod
    def permission_schema() -> dict[str, object]:
        """A permission of the manifest: its name, or an object with its name and the newest API level that it applies to, `maxSdkVersion`."""
        name = {"type": "string", "pattern": "^[A-Za-z][A-Za-z0-9_.]*$"}
        limited = AndroidContributions.object_schema({"name": name, "maxSdkVersion": {"type": "integer", "minimum": 1}}, ("name", "maxSdkVersion"))
        return {"anyOf": [name, limited]}

    @staticmethod
    def types() -> dict[str, ContributionType]:
        text = {"type": "string", "minLength": 1}
        relative = {"type": "string", "minLength": 1, "not": {"pattern": "^/|(^|/)\\.\\.(/|$)"}}
        names = {"type": "array", "items": {"type": "string", "minLength": 1}, "uniqueItems": True}
        element = {
            "type": "object",
            "additionalProperties": False,
            "minProperties": 1,
            "properties": {
                "attributes": {
                    "type": "object",
                    "propertyNames": {"pattern": "^[a-z][A-Za-z]*$", "not": {"const": "name"}},
                    "additionalProperties": {"type": "string"},
                    "description": 'Attributes of the element in the namespace of Android, without the prefix "android:", such as "supportsPictureInPicture".',
                },
                "children": {
                    "type": "array",
                    "items": {"type": "string", "pattern": "^\\s*<"},
                    "uniqueItems": True,
                    "description": 'Elements that the element holds, each one element of XML whose attributes take the prefix "android:", such as a "meta-data" or an "intent-filter".',
                },
            },
        }
        entries = (
            (
                AndroidContributions.MAVEN_REPOSITORY,
                {"url": {"type": "string", "pattern": '^https://[^\\s,"$]+$'}},
                ("url",),
                ("url",),
                MergeMode.UNIQUE,
                "The https address of a Maven repository that the module and its Gradle plugins come from.",
            ),
            (
                AndroidContributions.GRADLE_PLUGIN,
                {"id": {"type": "string", "pattern": "^[A-Za-z0-9_.-]+$"}, "version": {"type": "string", "pattern": "^[A-Za-z0-9_.+-]+$"}},
                ("id", "version"),
                ("id",),
                MergeMode.UNIQUE,
                "A Gradle plugin that the app module applies, by its id and version.",
            ),
            (
                AndroidContributions.MANIFEST_PLACEHOLDER,
                {"name": {"type": "string", "pattern": "^[A-Za-z][A-Za-z0-9_]*$"}, "value": {"type": ["string", "number", "boolean"]}},
                ("name", "value"),
                ("name",),
                MergeMode.UNIQUE,
                "A manifest placeholder, whose value the manifest of the module reads as ${name}.",
            ),
            (
                AndroidContributions.PROJECT_FILE,
                {"file": text, "destination": relative},
                ("destination",),
                ("destination",),
                MergeMode.UNIQUE,
                "A copy into the Android project: a file of the plugin, or a file parameter that names a file of the app, which is left out while the parameter has no value.",
            ),
            (
                AndroidContributions.ASSET_PACKS,
                {"fastFollow": names},
                (),
                (),
                MergeMode.EXCLUSIVE,
                "Delivers the named packs of the content from Google Play, those of fastFollow right after the install and the others when the app asks for them.",
            ),
            (
                AndroidContributions.MANIFEST,
                {"application": element, "activity": element},
                (),
                (),
                MergeMode.DICTIONARY,
                "Attributes and children of the application element and of the activity of the engine in the manifest of the app, such as picture in picture, the category of a game for cars or the categories of the launchers of glasses.",
            ),
            (
                AndroidContributions.AUTOMOTIVE_USES,
                {"uses": {"type": "array", "minItems": 1, "uniqueItems": True, "items": {"enum": list(AndroidContributions.AUTOMOTIVE_KINDS)}}},
                ("uses",),
                (),
                MergeMode.ACCUMULATE,
                "What the app shows in a car through the plugin, which joins the uses of every plugin into the one descriptor of Android Auto and Android Automotive OS.",
            ),
            (
                AndroidContributions.PERMISSIONS,
                {"permissions": {"type": "array", "minItems": 1, "uniqueItems": True, "items": AndroidContributions.permission_schema()}},
                ("permissions",),
                (),
                MergeMode.ACCUMULATE,
                'Permissions of the manifest of the app that the plugin needs, each a name or an object with its name and maxSdkVersion, which "platforms.android.manifest.removedPermissions" of the app removes like any other.',
            ),
            (
                AndroidContributions.DESUGARING,
                {},
                (),
                (),
                MergeMode.ACCUMULATE,
                "Turns on the desugaring of the core library of Java in the app module, which an SDK of the plugin that calls newer Java APIs on older Android versions needs, with the library desugar_jdk_libs at the version that the engine pins.",
            ),
        )
        types = {
            name: ContributionType(
                name=name,
                platforms=AndroidContributions.PLATFORMS,
                schema=MappingProxyType(AndroidContributions.object_schema(fields, required)),
                identity=identity,
                merge=merge,
                description=description,
            )
            for name, fields, required, identity, merge, description in entries
        }
        types[CoreContributions.URL_SCHEME] = CoreContributions.url_scheme(AndroidContributions.PLATFORMS, "joins the intent filters of the link activity of the app")
        types[CoreContributions.FILE_TYPE] = CoreContributions.file_type(AndroidContributions.PLATFORMS, "joins the intent filters of the link activity of the app by its MIME types")
        wear = {"module": {**CoreContributions.RELATIVE, "description": "The Gradle module of the Wear OS app, an application module relative to the plugin folder."}}
        types[CoreContributions.COMPANION_APP] = CoreContributions.companion_app(AndroidContributions.PLATFORMS, wear, ("module",), "Wear OS")
        types[CoreContributions.TOOLCHAIN_REQUIREMENT] = CoreContributions.toolchain_requirement(AndroidContributions.PLATFORMS, AndroidContributions.TOOLS)
        # Android starts an app through its activity alone, so it takes no helper executable and no launcher.
        product = CoreContributions.product_types(AndroidContributions.PLATFORMS, "Android places in the jniLibs folder of its ABI")
        types |= {name: product[name] for name in (CoreContributions.PRODUCT_LIBRARY, CoreContributions.PRODUCT_FILE, CoreContributions.LICENSE)}
        return types

    @staticmethod
    @functools.cache
    def version(name: str) -> str:
        """A version of the catalog of the Android libraries of the engine, such as `androidGradlePlugin` or `kotlin`."""
        with AndroidContributions.CATALOG.open("rb") as catalog:
            return str(tomllib.load(catalog)["versions"][name])

    @staticmethod
    def toolchain(context: ToolingContext) -> dict[str, ToolchainRequirements.Tool]:
        """The tools of the build that plugins name in their `toolchainRequirement`: the JDK of this machine and the tools that the generated project pins."""
        pins = {
            "androidGradlePlugin": AndroidContributions.version("androidGradlePlugin"),
            "compileSdk": f"{AndroidContributions.COMPILE_SDK}.{AndroidContributions.COMPILE_SDK_MINOR}",
            "gradle": Gradle.VERSION,
            "kotlin": AndroidContributions.version("kotlin"),
            "ndk": AndroidNdk.VERSION,
        }
        tools = {name: ToolchainRequirements.Tool(AndroidContributions.TOOLS[name], lambda pin=pin: pin, True, "") for name, pin in pins.items()}
        java = Java(context.environment)
        tools["java"] = ToolchainRequirements.Tool("the JDK", lambda: java.version(context.process), False, 'Install a newer JDK and set "JAVA_HOME" to its folder.')
        return tools

    @staticmethod
    def parts() -> MappingProxyType[str, frozenset[str]]:
        """The parts of plugins that the Android backend reads: the Android part, whose library module joins the project and whose plugin class the runtime creates when the process starts, and the engine part, which the library of the app links in."""
        return MappingProxyType({PluginPart.ANDROID: AndroidContributions.PLATFORMS, PluginPart.ENGINE: AndroidContributions.PLATFORMS})

    @staticmethod
    def section() -> OverrideSection:
        name = {"type": "string", "pattern": "^[A-Za-z][A-Za-z0-9_.]*$"}
        names = {"type": "array", "items": name, "uniqueItems": True}
        attribute = {"pattern": "^[a-z][A-Za-z]*$"}
        manifest = {
            "applicationAttributes": {
                "type": "object",
                "propertyNames": {**attribute, "not": {"const": "name"}},
                "additionalProperties": {"type": "string"},
                "description": "Attributes of the application element, such as allowBackup, which win over the ones of the backend.",
            },
            "activityAttributes": {
                "type": "object",
                "propertyNames": attribute,
                "additionalProperties": {"type": "string"},
                "description": 'Attributes of the activity of the app, such as windowSoftInputMode, besides the ones that the engine needs and the orientation of "orientation", which they may repeat but not change.',
            },
            "features": {
                "type": "object",
                "propertyNames": name,
                "additionalProperties": {"type": "boolean"},
                "description": "The features of the device by their names, such as android.hardware.touchscreen, each true when the app requires it and false when it only uses it. The app uses a touchscreen, both screen orientations, the TV interface and gamepads without requiring them unless it says so.",
            },
            "permissions": {
                "type": "array",
                "items": AndroidContributions.permission_schema(),
                "uniqueItems": True,
                "description": "Permissions that the app adds, each a name or an object with its name and the newest API level that it applies to, maxSdkVersion.",
            },
            "removedPermissions": names,
            "profileable": {
                "type": "boolean",
                "default": True,
                "description": "Whether the profilers of a connected computer read the app in every build, true by default. They see its call stacks and times and never its memory.",
            },
        }
        properties = {
            "manifest": AndroidContributions.object_schema(manifest, ()),
            "targetSdkVersion": {
                "type": "integer",
                "minimum": 1,
                "default": AndroidContributions.TARGET_SDK,
                "description": f"The API level that the app targets, {AndroidContributions.TARGET_SDK} by default, from the oldest API level of the app up to the one that the engine compiles against, {AndroidContributions.COMPILE_SDK}.",
            },
            "xrStart": {
                "enum": ["panel", "immersive"],
                "default": "panel",
                "description": 'How a headset starts an app that turns on "xr.openXr": as a panel, which opens its immersive sessions through a spatial container of OpenXR, or immersive, with the whole view for the app, "panel" by default.',
            },
            "minify": {"type": "boolean", "default": True, "description": "Whether a release build keeps only the code and the resources that the app reaches, through R8, true by default."},
            "gradleProperties": {
                "type": "object",
                "propertyNames": {"pattern": "^[A-Za-z][A-Za-z0-9_.-]*$"},
                "additionalProperties": {"type": ["string", "number", "boolean"]},
                "description": "Properties of gradle.properties, such as org.gradle.jvmargs, which win over the ones of the backend, besides the ones that the engine needs, which they may repeat but not change.",
            },
        }
        return OverrideSection(
            name=AndroidContributions.SECTION,
            platforms=AndroidContributions.PLATFORMS,
            schema=MappingProxyType(AndroidContributions.object_schema(properties, ())),
            contribution_keys=MappingProxyType({}),
            description="The Android app: the manifest, the oldest API level and the one that it targets, how a headset starts it, the shrinking of a release and the properties of Gradle.",
        )
