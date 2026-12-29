from collections.abc import Mapping
from typing import ClassVar

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.model.app_category import AppCategory
from haylen.model.app_languages import AppLanguages
from haylen.model.core_contributions import CoreContributions
from haylen.model.file_type import FileType
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.android.android_automotive_app import AndroidAutomotiveApp
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_form_factor import AndroidFormFactor
from haylen.platforms.android.android_languages import AndroidLanguages
from haylen.platforms.android.android_manifest_additions import AndroidManifestAdditions
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.platforms.android.android_template import AndroidTemplate


class AndroidManifestFile:
    """Writes the manifest of the app module from the template: the permissions that every app gets and those that the `android.permissions` contributions of the plugins give, unless `platforms.android.manifest.removedPermissions` of `haylen.json` names them, which the merged manifest then leaves out whichever library brings them, and the ones the app adds, which win over the others, the features that the app uses, which it requires only where `features` says so, the attributes of the application, the category of `category` where Android has one, the game mode of a game and the ones the app gives, the attributes of the activity, the status bar, the library that the activity loads, the devices of the build with the hardware that a build for watches or cars requires and the launchers that list the activity, the attributes and children that the `android.manifest` contributions of the plugins give the application and the activity, the meta-data of the descriptor that joins the `android.automotiveUses` contributions, the provider that starts the native parts of the plugins, the link activity with the URL schemes of the `urlScheme` contributions and the MIME types of the `fileType` contributions and, for an app that turns on `xr.openXr`, what the loader of OpenXR needs to find the runtime of a headset and how a headset starts the app, as a panel or immersive, as `platforms.android.xrStart` says."""

    PATH = "app/src/main/AndroidManifest.xml"
    # The permissions of the template, which network access, the network events, the rumble of gamepads and the local network need.
    DEFAULT_PERMISSIONS = ("android.permission.INTERNET", "android.permission.ACCESS_NETWORK_STATE", "android.permission.VIBRATE")
    ORIENTATIONS: ClassVar[dict[str, str]] = {"landscape": "sensorLandscape", "portrait": "sensorPortrait", "any": "fullSensor"}
    # The features that the app uses without requiring them, which `features` of the section requires or adds to.
    DEFAULT_FEATURES: ClassVar[dict[str, bool]] = {
        "android.hardware.touchscreen": False,
        "android.hardware.screen.portrait": False,
        "android.hardware.screen.landscape": False,
        "android.software.leanback": False,
        "android.hardware.gamepad": False,
    }
    # The feature of Android TV, which a build that no TV runs leaves out.
    TELEVISION_FEATURE = "android.software.leanback"
    # The permissions of the broker of OpenXR runtimes, which Android grants at the install without asking and which the loader of OpenXR needs to reach the runtime of the headset.
    OPEN_XR_PERMISSIONS = ("org.khronos.openxr.permission.OPENXR", "org.khronos.openxr.permission.OPENXR_SYSTEM")
    # The features of OpenXR and of the head tracking of headsets, which an app of OpenXR uses without requiring them, so phones and tablets still run it.
    OPEN_XR_FEATURES: ClassVar[dict[str, bool]] = {"android.software.xr.api.openxr": False, "android.hardware.vr.headtracking": False}
    # The library of the OpenXR runtime of Android XR, which the system loads into an app only when the app declares it.
    OPEN_XR_LIBRARY = "libopenxr.google.so"
    # The category under which the launchers of headsets list the apps that start immersive.
    OPEN_XR_CATEGORY = "org.khronos.openxr.intent.category.IMMERSIVE_HMD"
    # The start modes of Android XR for each value of `platforms.android.xrStart`: a panel in a space that the system manages, whose immersive sessions show through a spatial container, or immersive with the whole view for the app.
    XR_START_MODES: ClassVar[dict[str, str]] = {"panel": "XR_ACTIVITY_START_MODE_FULL_SPACE_MANAGED", "immersive": "XR_ACTIVITY_START_MODE_FULL_SPACE_UNMANAGED"}
    XR_START = "xrStart"
    # The attributes of the activity that the engine needs, each with the reason, which `activityAttributes` of the section may repeat but not change.
    FIXED_ACTIVITY: ClassVar[dict[str, tuple[str, ...]]] = {
        "name": ("dev.haylen.HaylenActivity", "the engine, whose activity runs the app,"),
        "configChanges": (
            "orientation|screenSize|screenLayout|smallestScreenSize|keyboard|keyboardHidden|navigation|touchscreen|density|uiMode|colorMode|locale|layoutDirection|fontScale|fontWeightAdjustment|mcc|mnc",
            "the engine, which takes every change of the configuration itself instead of starting the app again,",
        ),
        "exported": ("true", "the launcher, which starts the activity from outside the app,"),
        "launchMode": ("singleTop", "the engine, whose single activity keeps the screens of plugins over the app when the launcher brings it back,"),
    }
    # The values of `android:appCategory`, which an app without a category and the other categories of an app leave out.
    CATEGORIES: ClassVar[dict[AppCategory, str]] = {
        AppCategory.GAME: "game",
        AppCategory.PRODUCTIVITY: "productivity",
        AppCategory.GRAPHICS: "image",
        AppCategory.MUSIC: "audio",
        AppCategory.VIDEO: "video",
        AppCategory.SOCIAL: "social",
    }

    @staticmethod
    def manifest_section(product: ResolvedProduct) -> Mapping[str, object]:
        section = product.primary.setting(AndroidContributions.SECTION, "manifest", {})
        return Frozen.thaw(section)

    @staticmethod
    def removed_permissions(product: ResolvedProduct) -> tuple[str, ...]:
        return tuple(AndroidManifestFile.manifest_section(product).get("removedPermissions", ()))

    @staticmethod
    def permission_name(entry: object) -> str:
        """The name of a permission of `permissions`, which is the name alone or an object with its `name` and `maxSdkVersion`."""
        return str(entry["name"]) if isinstance(entry, Mapping) else str(entry)

    @staticmethod
    def wider(held: object | None, entry: object) -> object:
        """The one of two entries of a permission that holds on more API levels: the name alone, which holds on every level, or the entry with the newer `maxSdkVersion`."""
        if held is None:
            return entry
        if not isinstance(held, Mapping) or not isinstance(entry, Mapping):
            return AndroidManifestFile.permission_name(entry)
        return held if int(held["maxSdkVersion"]) >= int(entry["maxSdkVersion"]) else entry

    @staticmethod
    def needed_permissions(product: ResolvedProduct, defaults: tuple[str, ...]) -> dict[str, object]:
        """The permissions that every app of the build gets and those that the `android.permissions` contributions of the plugins give, by name, where a permission that several owners give holds on every API level that one of them needs it on."""
        needed: dict[str, object] = {name: name for name in defaults}
        for contribution in product.primary.of_type(AndroidContributions.PERMISSIONS):
            for entry in contribution.field("permissions"):
                name = AndroidManifestFile.permission_name(entry)
                needed[name] = AndroidManifestFile.wider(needed.get(name), entry)
        return needed

    @staticmethod
    def permission_line(entry: object) -> str:
        name = AndroidTemplate.xml(AndroidManifestFile.permission_name(entry))
        if isinstance(entry, Mapping) and "maxSdkVersion" in entry:
            return f'    <uses-permission android:name="{name}" android:maxSdkVersion="{int(entry["maxSdkVersion"])}" />'
        return f'    <uses-permission android:name="{name}" />'

    @staticmethod
    def activity_attributes(product: ResolvedProduct, manifest: Mapping[str, object]) -> dict[str, str]:
        """The attributes of the activity: the ones that the engine needs, the orientation of `orientation` and the ones that `activityAttributes` gives, which fails with both owners for a value that contradicts the engine or `orientation`."""
        app = product.app
        orientation = str(app.document.get("orientation", "landscape"))
        owned = {name: value for name, (value, _) in AndroidManifestFile.FIXED_ACTIVITY.items()}
        owners = {name: owner for name, (_, owner) in AndroidManifestFile.FIXED_ACTIVITY.items()}
        owned["screenOrientation"] = AndroidManifestFile.ORIENTATIONS[orientation]
        owners["screenOrientation"] = f'"orientation" of `{app.origin}`, which is "{orientation}",'

        additions = AndroidManifestAdditions.of(product, AndroidManifestAdditions.ACTIVITY)
        contributed = additions.joined({name: (value, owners[name]) for name, value in owned.items()})
        for name, value in additions.attributes.items():
            owned.setdefault(name, value)
            owners.setdefault(name, additions.described_owners)

        given = dict(manifest.get("activityAttributes", {}))
        problems = [
            f'The key "platforms.android.manifest.activityAttributes.{name}" is "{value}", while {owners[name]} gives "{owned[name]}".'
            for name, value in given.items()
            if name in owned and str(value) != owned[name]
        ]
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The activity attributes of `{app.origin}` contradict the values of other owners. Remove the keys, or make them agree:\n{lines}", origin=app.origin)
        fixed = {name: value for name, value in owned.items() if name not in contributed}
        return {**fixed, **contributed, **{name: AndroidTemplate.xml(str(value)) for name, value in given.items()}}

    @staticmethod
    def open_xr_queries() -> str:
        """The queries that let the loader of OpenXR see the broker of runtimes, the runtimes and their API layers, which the visibility of packages of Android hides from an app otherwise."""
        return "\n".join(
            [
                "",
                "    <!-- The loader of OpenXR finds the runtime of the headset and its API layers through the broker of runtimes, which Android shows the app only through these queries. -->",
                "    <queries>",
                '        <provider android:authorities="org.khronos.openxr.runtime_broker;org.khronos.openxr.system_runtime_broker" />',
                "        <intent>",
                '            <action android:name="org.khronos.openxr.OpenXRRuntimeService" />',
                "        </intent>",
                "        <intent>",
                '            <action android:name="org.khronos.openxr.OpenXRApiLayerService" />',
                "        </intent>",
                "    </queries>",
            ]
        )

    @staticmethod
    def xr_start(product: ResolvedProduct, open_xr: bool) -> str:
        """How a headset starts the app, `panel` unless `platforms.android.xrStart` says `immersive`, which fails for an app that does not turn on `xr.openXr`."""
        start = str(product.primary.setting(AndroidContributions.SECTION, AndroidManifestFile.XR_START, "panel"))
        given = AndroidManifestFile.XR_START not in product.primary.defaulted_settings.get(AndroidContributions.SECTION, frozenset())
        if given and not open_xr:
            app = product.app
            raise InvalidManifestError(
                f'The key "platforms.android.xrStart" of `{app.origin}` says how a headset starts the app, which only an app that reaches OpenXR has. Set "xr.openXr" to true, or remove the key.',
                origin=app.origin,
            )
        return start

    @staticmethod
    def xr_application(start: str) -> str:
        """The library of the OpenXR runtime of Android XR and the start mode of the app, which a headset of Android XR reads before the activity starts."""
        return "\n".join(
            [
                "        <!-- Android XR loads its OpenXR runtime into the app only through this library, which other devices do not have. -->",
                f'        <uses-native-library android:name="{AndroidManifestFile.OPEN_XR_LIBRARY}" android:required="false" />',
                "        <!-- How Android XR starts the app, as `platforms.android.xrStart` of `haylen.json` says. -->",
                "        <property",
                '            android:name="android.window.PROPERTY_XR_ACTIVITY_START_MODE"',
                f'            android:value="{AndroidManifestFile.XR_START_MODES[start]}" />',
            ]
        )

    @staticmethod
    def xr_activity(start: str) -> str:
        """The hint that tells the OpenXR runtime that the activity shows as a panel and goes immersive through a spatial container, for an app that starts as a panel."""
        if start != "panel":
            return ""
        return "\n".join(
            [
                "            <!-- The activity shows the app as a panel and its immersive sessions through a spatial container of OpenXR. -->",
                "            <property",
                '                android:name="org.khronos.openxr.PROPERTY_ACTIVITY_HINT_XR_SPATIAL_CONTAINER_USED_BOUNDS_MODES"',
                '                android:value="2d_panel|immersive" />',
            ]
        )

    @staticmethod
    def features(product: ResolvedProduct, manifest: Mapping[str, object], form_factor: AndroidFormFactor, open_xr: bool) -> dict[str, bool]:
        """The features of the manifest: the ones that the app uses without requiring them, but the TV on a build that no TV runs, the hardware that a build for watches or cars requires and the ones that `features` gives, which fails for a feature that the devices of the build require and `features` does not."""
        features = {name: required for name, required in AndroidManifestFile.DEFAULT_FEATURES.items() if form_factor.is_television or name != AndroidManifestFile.TELEVISION_FEATURE}
        if open_xr:
            features |= AndroidManifestFile.OPEN_XR_FEATURES
        if form_factor.feature is not None:
            features[form_factor.feature] = True
        given = dict(manifest.get("features", {}))
        if form_factor.feature is not None and given.get(form_factor.feature) is False:
            app = product.app
            raise InvalidManifestError(
                f'The key "platforms.android.manifest.features.{form_factor.feature}" of `{app.origin}` is false, while the format "{form_factor.package_format}" of the profile "{app.profile.name}" builds the app for the devices that require it. Remove the key.',
                origin=app.origin,
            )
        return features | given

    @staticmethod
    def form_factor(form_factor: AndroidFormFactor) -> str:
        """The meta-data of the application that the devices of the build read, such as the mark of an app for watches that runs without a phone."""
        lines = []
        for name in form_factor.meta_data:
            lines += [
                "        <!-- The devices of the build read this meta-data, such as a watch that runs the app without an app on a paired phone. -->",
                "        <meta-data",
                f'            android:name="{name}"',
                '            android:value="true" />',
            ]
        return "\n".join(lines)

    @staticmethod
    def launcher(product: ResolvedProduct, form_factor: AndroidFormFactor, immersive: bool) -> str:
        """The intent filter through which the launchers of the devices list the activity, the launcher of Android TV on a build that TVs run and the launcher of the headsets of OpenXR for an app that starts immersive, or nothing on a car that lists the app through the service of a plugin."""
        if not form_factor.has_launcher(product):
            return "            <!-- The car lists the app through the service of a plugin that it binds to, such as a media browser or a car app service, so its launcher leaves the activity out. -->"
        categories = ["android.intent.category.LAUNCHER"]
        if form_factor.is_television:
            categories.append("android.intent.category.LEANBACK_LAUNCHER")
        if immersive:
            categories.append(AndroidManifestFile.OPEN_XR_CATEGORY)
        lines = ["            <intent-filter>", '                <action android:name="android.intent.action.MAIN" />']
        lines += [f'                <category android:name="{category}" />' for category in categories]
        lines.append("            </intent-filter>")
        return "\n".join(lines)

    @staticmethod
    def url_schemes(product: ResolvedProduct) -> tuple[str, ...]:
        """The schemes of the `urlScheme` contributions, whose links open the app."""
        return tuple(str(contribution.field("scheme")) for contribution in product.primary.of_type(CoreContributions.URL_SCHEME))

    @staticmethod
    def provider(product: ResolvedProduct) -> str:
        """The provider that starts the native parts of the plugins when the process starts, for an app whose plugins name a class in their Android part, or nothing."""
        parts = [plugin.part(PluginPart.ANDROID) for plugin in product.plugins]
        if not any(part is not None and part.field("class") is not None for part in parts):
            return ""
        return "\n".join(
            [
                "        <!-- Starts the native parts of the plugins before `Application.onCreate`. Providers with a higher `initOrder` start first, so the providers that SDKs start with at 100 have run and the ones that keep the default of 0 have not. -->",
                "        <provider",
                f'            android:name="{AndroidPlatform.PLUGIN_PROVIDER}"',
                '            android:authorities="${applicationId}.haylen-plugins"',
                '            android:exported="false"',
                '            android:initOrder="50" />',
            ]
        )

    @staticmethod
    def opens_app(product: ResolvedProduct) -> bool:
        """Whether links or files open the app through the link activity of the `haylen-links` library."""
        return bool(AndroidManifestFile.url_schemes(product) or FileType.of(product.primary))

    @staticmethod
    def links(schemes: tuple[str, ...], file_types: tuple[FileType, ...]) -> str:
        """The link activity of the `haylen-links` library with an intent filter for each URL scheme and one for each type of file, which matches the `content` URIs of its MIME types, or nothing for an app that neither opens."""
        if not schemes and not file_types:
            return ""
        lines = [
            "        <!-- The links of the URL schemes and the files of the types of the plugins open the app through the link activity of the `haylen-links` library, which hands each one to the app. -->",
            "        <activity",
            '            android:name="dev.haylen.HaylenLinkActivity"',
            '            android:exported="true">',
        ]
        for scheme in schemes:
            lines += [
                "            <intent-filter>",
                '                <action android:name="android.intent.action.VIEW" />',
                '                <category android:name="android.intent.category.DEFAULT" />',
                '                <category android:name="android.intent.category.BROWSABLE" />',
                f'                <data android:scheme="{AndroidTemplate.xml(scheme)}" />',
                "            </intent-filter>",
            ]
        for file_type in file_types:
            lines += [
                "            <intent-filter>",
                '                <action android:name="android.intent.action.VIEW" />',
                '                <category android:name="android.intent.category.DEFAULT" />',
                '                <data android:scheme="content" />',
                *(f'                <data android:mimeType="{AndroidTemplate.xml(mime_type)}" />' for mime_type in file_type.mime_types),
                "            </intent-filter>",
            ]
        lines.append("        </activity>")
        return "\n".join(lines)

    @staticmethod
    def profileable() -> str:
        return (
            "        <!-- The profilers of a connected computer, such as Perfetto and `simpleperf`, read the app on Android 10 and later, also the release that people get. They see its call stacks and times and never its memory. -->\n"
            '        <profileable android:shell="true" tools:targetApi="29" />'
        )

    @staticmethod
    def render(product: ResolvedProduct, library: str) -> str:
        app = product.app
        manifest = AndroidManifestFile.manifest_section(product)
        added = {AndroidManifestFile.permission_name(entry): entry for entry in manifest.get("permissions", ())}
        removed = list(manifest.get("removedPermissions", ()))
        both = sorted(set(added) & set(removed))
        if both:
            raise InvalidManifestError(f'The section "platforms.android.manifest" of `{app.origin}` both adds and removes the permission "{both[0]}". Keep it in one of the lists.', origin=app.origin)

        open_xr = product.uses_open_xr
        start = AndroidManifestFile.xr_start(product, open_xr)
        form_factor = AndroidFormFactor.of(product)
        defaults = AndroidManifestFile.DEFAULT_PERMISSIONS + form_factor.permissions + (AndroidManifestFile.OPEN_XR_PERMISSIONS if open_xr else ())
        permissions = AndroidManifestFile.needed_permissions(product, defaults) | added
        lines = [AndroidManifestFile.permission_line(entry) for name, entry in permissions.items() if name not in removed]
        lines += [f'    <uses-permission android:name="{AndroidTemplate.xml(permission)}" tools:node="remove" />' for permission in removed]

        attributes = {"allowBackup": "true", "enableOnBackInvokedCallback": "true", "icon": "@mipmap/ic_launcher", "label": AndroidTemplate.text(app.name), "theme": "@style/Theme.Haylen.Splash"}
        # The launcher of Android TV shows the banner of the app.
        if form_factor.is_television:
            attributes = {"banner": "@drawable/banner", **attributes}
        category = AndroidManifestFile.CATEGORIES.get(app.category) if app.category is not None else None
        if category is not None:
            attributes["appCategory"] = category
        if AppLanguages.of(app):
            attributes["localeConfig"] = AndroidLanguages.RESOURCE
        # A game takes the game mode and the game dashboard of Android.
        if app.category is AppCategory.GAME:
            attributes["isGame"] = "true"
        additions = AndroidManifestAdditions.of(product, AndroidManifestAdditions.APPLICATION)
        attributes |= additions.joined({})
        given = dict(manifest.get("applicationAttributes", {}))
        contradicting = [
            f'The key "platforms.android.manifest.applicationAttributes.{name}" is "{value}", while {additions.described_owners} gives "{additions.attributes[name]}".'
            for name, value in given.items()
            if name in additions.attributes and str(value) != additions.attributes[name]
        ]
        if contradicting:
            lines = "\n".join(f"  {problem}" for problem in contradicting)
            raise InvalidManifestError(f"The application attributes of `{app.origin}` contradict the values of other owners. Remove the keys, or make them agree:\n{lines}", origin=app.origin)
        for name, value in given.items():
            attributes[name] = AndroidTemplate.xml(str(value))

        features = AndroidManifestFile.features(product, manifest, form_factor, open_xr)
        tokens = {
            "PERMISSIONS": "\n".join(lines),
            "FEATURES": "\n".join(f'    <uses-feature android:name="{AndroidTemplate.xml(name)}" android:required="{str(required).lower()}" />' for name, required in features.items()),
            "APPLICATION_ATTRIBUTES": "\n".join(f'        android:{name}="{value}"' for name, value in attributes.items()),
            "PROFILEABLE": AndroidManifestFile.profileable() if manifest.get("profileable", True) else "",
            "ACTIVITY_ATTRIBUTES": "\n".join(f'            android:{name}="{value}"' for name, value in AndroidManifestFile.activity_attributes(product, manifest).items()),
            "QUERIES": AndroidManifestFile.open_xr_queries() if open_xr else "",
            "XR_APPLICATION": AndroidManifestFile.xr_application(start) if open_xr else "",
            "XR_ACTIVITY": AndroidManifestFile.xr_activity(start) if open_xr else "",
            "APPLICATION_CHILDREN": additions.lines("        "),
            "ACTIVITY_CHILDREN": AndroidManifestAdditions.of(product, AndroidManifestAdditions.ACTIVITY).lines("            "),
            "FORM_FACTOR": AndroidManifestFile.form_factor(form_factor),
            "AUTOMOTIVE": AndroidAutomotiveApp.meta_data(product),
            "LAUNCHER": AndroidManifestFile.launcher(product, form_factor, open_xr and start == "immersive"),
            "LIBRARY": library,
            "STATUS_BAR": str(app.section("window").get("statusBar", "hidden")),
            "NAVIGATION_BAR": str(app.section("window").get("navigationBar", False)).lower(),
            "PLUGINS": AndroidManifestFile.provider(product),
            "LINKS": AndroidManifestFile.links(AndroidManifestFile.url_schemes(product), FileType.of(product.primary)),
        }
        return AndroidTemplate.render(AndroidTemplate.PROJECT / AndroidManifestFile.PATH, tokens)
