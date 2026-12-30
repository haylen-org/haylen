import json
from collections.abc import Mapping
from pathlib import Path
from typing import ClassVar

from haylen.content.icon_set import IconSet
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.core_contributions import CoreContributions
from haylen.model.file_type import FileType
from haylen.model.merged_contribution import MergedContribution
from haylen.model.plugin_list import PluginList
from haylen.model.plugin_part import PluginPart
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.model.resolved_product import ResolvedProduct
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.native.prefix_maps import PrefixMaps
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.platforms.apple.app_clip import AppClip
from haylen.platforms.apple.app_extension import AppExtension
from haylen.platforms.apple.apple_build_settings import AppleBuildSettings
from haylen.platforms.apple.apple_contributions import AppleContributions
from haylen.platforms.apple.apple_icon import AppleIcon
from haylen.platforms.apple.apple_native_libraries import AppleNativeLibraries
from haylen.platforms.apple.apple_product_files import AppleProductFiles
from haylen.platforms.apple.apple_scenes import AppleScenes
from haylen.platforms.apple.apple_sdk_files import AppleSdkFiles
from haylen.platforms.apple.immersive_spaces import ImmersiveSpaces
from haylen.platforms.apple.info_plist_keys import InfoPlistKeys
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.platforms.apple.privacy_manifest import PrivacyManifest
from haylen.platforms.apple.property_lists import PropertyLists
from haylen.platforms.apple.splash_catalog import SplashCatalog
from haylen.platforms.apple.watch_app import WatchApp
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.toolchains.xcode_provisioning import XcodeProvisioning
from haylen.toolchains.xcodegen import XcodeGen


class AppleProject:
    """Generates the Xcode project of a product into `project/` of its folders: the XcodeGen spec `project.yml` with one app target for the platform of the target and a target per app extension, the files of the template of that platform, which the `files` of the sections of `haylen.json` replace, the Info.plist, entitlements and privacy manifest joined from the template, the engine, the plugins and the app, `haylen-plugins.json` at the root of the resources of the app with the class and the scenes of every plugin that runs a native part on the platform, the splash assets, the package or the protected release with its bootstrap, the App Clip of an `appVariant` contribution with its own package or release, the native libraries with the list of those that link statically `HaylenAppNativeLibraries.cpp`, and the engine parts of the plugins with their list `HaylenAppPlugins.cpp`. The app compiles the Apple sources of its plugins, and a C++ app compiles its `cpp` sources too, against the headers of `Haylen.xcframework`, while an app that runs Lua links the Lua layer of `HaylenLua.xcframework`, whose Lua player is the application of a Lua app, and the plugin list of the app of a language runtime defines its application, so it links no Lua. XcodeGen writes `App.xcodeproj` into the build folder of the product whenever the spec changes."""

    TEMPLATE = Path(__file__).resolve().parent / "template"
    XCODE_PROJECT = "App.xcodeproj"
    SPEC = "project.yml"
    CONFIG = "App.xcconfig"
    INFO_PLIST = "Info.plist"
    ENTITLEMENTS = "App.entitlements"
    APPLICATION_GROUPS = "com.apple.security.application-groups"

    # The targets whose apps open the files of the person where they lie, as every app of the Mac does.
    OPENS_IN_PLACE = ("macos", "catalyst")
    PRIVACY = "PrivacyInfo.xcprivacy"
    BOOTSTRAP = ReleaseTool.BOOTSTRAP_FILE
    PACKAGE = "app"
    TARGET = "App"
    MODULE = "HaylenApp"
    BRIDGING_HEADER = "HaylenBridging.h"
    SPLASH_LOGO = "splash-logo.svg"
    # The SDK that the project names for each platform of Xcode, whose simulator the destination of a build picks.
    SDKROOTS: ClassVar[dict[str, str]] = {"macOS": "macosx", "iOS": "iphoneos", "tvOS": "appletvos", "visionOS": "xros"}
    # The setting of the oldest system version of each platform of Xcode.
    DEPLOYMENT_TARGETS: ClassVar[dict[str, str]] = {"macOS": "MACOSX_DEPLOYMENT_TARGET", "iOS": "IPHONEOS_DEPLOYMENT_TARGET", "tvOS": "TVOS_DEPLOYMENT_TARGET", "visionOS": "XROS_DEPLOYMENT_TARGET"}
    # The files of the template that every target takes from the root of the template, besides the files of the folder of its platform.
    ROOT_FILES = ("main.m", BRIDGING_HEADER)
    # The bootstrap of a Debug build reads the package as it is and stops a build of the project where the preprocessor marks a release, which needs the protected release.
    DEVELOPMENT_BOOTSTRAP = "\n".join(
        [
            "// Written by the Apple backend for the Debug configuration, which ships the package of the app as it is. A Release build ships the protected release with the bootstrap of the app, which a Release preparation writes.",
            "#if !DEBUG",
            '#error "The project holds the development package of the app, which release builds never ship. Prepare the app in the \\"Release\\" configuration."',
            "#endif",
            "",
        ]
    )

    def __init__(self, context: ToolingContext, product: ResolvedProduct, target: XcodeTarget, folders: ProductFolders) -> None:
        self.context = context
        self.product = product
        self.target = target
        self.folders = folders
        self.project = product.primary
        self.sdk = product.primary.sdk
        self.tree = GeneratedTree(folders.project)
        self.product_files = AppleProductFiles(context, product, target, self.tree)

    @property
    def xcode_project(self) -> Path:
        return self.folders.build / AppleProject.XCODE_PROJECT

    def in_project(self, name: str) -> str:
        """The full path of a generated file, which build settings name, since Xcode reads their paths from the folder of `App.xcodeproj` in the build folder."""
        return str(self.folders.project / name)

    def generate(self) -> GeneratedTree:
        """Writes every file of the project and returns the tree, whose `finish` the preparation calls before `generate_xcode_project`."""
        files = self.template_files()
        for name, path in files.items():
            if name != AppleProject.INFO_PLIST:
                self.tree.copy(name, path)
        clip = self.app_clip()
        self.write_content(AppleProject.PACKAGE, ReleasePackage.of(self.product), self.product.request.previous_release)
        self.write_bootstrap()
        info = self.write_info_plist(files[AppleProject.INFO_PLIST])
        entitlements = self.write_entitlements(clip)
        if clip is not None:
            self.write_clip(clip, info)
        self.write_privacy()
        self.tree.write_bytes(PluginList.FILE, self.plugin_list())
        if self.target.launch_screen:
            SplashCatalog.write(self.tree, self.product.app, AppleProject.TEMPLATE / AppleProject.SPLASH_LOGO)
        self.tree.copy_folder(AppleSdkFiles.SWIFT_HELPERS_NAME, self.sdk.file(AppleSdkFiles.SWIFT_HELPERS))

        native = AppleNativeLibraries(self.context, self.product, self.target, self.folders.build, PrefixMaps.of(self.product, self.folders)).place()
        statics = {library.name: library.symbols for library in native.statics}
        self.tree.write_bytes(LinkedLibraryList.FILE, LinkedLibraryList.source(statics).encode("utf-8"))
        self.tree.write_bytes(EnginePartList.FILE, EnginePartList.source(self.project.engine_parts, self.project.built_in_plugins, self.project.app).encode("utf-8"))
        extensions = dict(AppExtension.target(self.tree, extension, self.target, self.signing()) for extension in self.project.of_type(AppleContributions.APP_EXTENSION))
        companions = self.project.of_type(CoreContributions.COMPANION_APP)
        if companions:
            icon = WatchApp.phone_icon(files, self.product.app)
            extensions |= WatchApp(self.tree, companions[0], self.product.app, self.app_groups(), self.signing(), self.in_project(AppleProject.CONFIG), icon).targets()
        self.tree.write_bytes(AppleProject.CONFIG, self.xcconfig().encode("utf-8"))
        spec = self.spec(entitlements, native, extensions, clip)
        header = f"# Written by the Apple backend for XcodeGen {XcodeGen.VERSION} from `haylen.json`, the plugins of the app and the engine SDK.\n"
        self.tree.write_bytes(AppleProject.SPEC, (header + json.dumps(spec, indent=4) + "\n").encode("utf-8"))
        return self.tree

    def generate_xcode_project(self) -> None:
        """Generates the Xcode project from the spec once the preparation ended, with the changes of the `afterPrepare` scripts of the app, when the spec changed or the Xcode project is missing."""
        if AppleProject.SPEC in self.tree.changed or not (self.xcode_project / "project.pbxproj").is_file():
            self.context.terminal.step(f"Generating `{Repository.shown(self.xcode_project)}` with XcodeGen")
            self.folders.build.mkdir(parents=True, exist_ok=True)
            command = [XcodeGen.path(self.context), "generate", "--quiet", "--spec", self.folders.project / AppleProject.SPEC, "--project", self.folders.build, "--project-root", self.folders.build]
            self.context.process.run(command, cwd=self.folders.project)

    def template_files(self) -> dict[str, Path]:
        """The files of the template of the platform by their path in the project, with the icon of the app in place of the one of the template and the `files` of the sections of `haylen.json` in place of the template files and folders they name."""
        files = {name: AppleProject.TEMPLATE / name for name in AppleProject.ROOT_FILES}
        platform = AppleProject.TEMPLATE / self.target.folder
        files |= {path.relative_to(platform).as_posix(): path for path in sorted(platform.rglob("*")) if path.is_file() and path.name != ".DS_Store"}
        if not self.target.launch_screen:
            files = {name: path for name, path in files.items() if name != "LaunchScreen.storyboard"}
        files |= IconSet(self.context, self.product).draw(AppleIcon.pictures(self.target.folder))

        replaced: dict[str, str] = {}
        for section, settings in self.project.settings.items():
            for destination, source in Frozen.thaw(settings.get("files", {})).items():
                key = f"platforms.{section}.files.{destination}"
                if destination in replaced:
                    raise InvalidManifestError(
                        f'The keys "{replaced[destination]}" and "{key}" of `{self.product.app.origin}` both replace `{destination}`. Keep one of them.', origin=self.product.app.origin
                    )
                inside = [name for name in files if name == destination or name.startswith(f"{destination}/")]
                if not inside:
                    known = ", ".join(f'"{name}"' for name in sorted({name.split("/")[0] for name in files}))
                    raise InvalidManifestError(
                        f'The key "{key}" of `{self.product.app.origin}` names `{destination}`, which the template of "{self.target.name}" does not hold. It replaces {known} or a file inside them.',
                        origin=self.product.app.origin,
                    )
                replaced[destination] = key
                for name in inside:
                    del files[name]
                given = self.product.app.folder / source
                if given.is_file():
                    files[destination] = given
                    continue
                files |= {f"{destination}/{path.relative_to(given).as_posix()}": path for path in sorted(given.rglob("*")) if path.is_file() and path.name != ".DS_Store"}
        return files

    def write_content(self, folder: str, source: ReleasePackage, previous: Path | None) -> None:
        """Writes into a folder of the project the package of a Debug build as it is, or the part of the protected release of a Release build that ships with the app, which follows the release that `previous` names."""
        if self.product.configuration is Configuration.DEBUG:
            for name, path in source.package.files().items():
                self.tree.copy(f"{folder}/{name}", path)
            return

        release = ReleaseTool.of(self.context, self.product).build(source, XcodeTarget.RELEASE_PROFILE, previous)
        self.tree.copy_folder(folder, release.shipped)

    def write_bootstrap(self) -> None:
        """Writes the bootstrap that the app and its App Clip compile in: the one of a Debug build, which stops a release build, or the one that opens the protected releases of the app with its keys."""
        if self.product.configuration is Configuration.DEBUG:
            self.tree.write_bytes(AppleProject.BOOTSTRAP, AppleProject.DEVELOPMENT_BOOTSTRAP.encode("utf-8"))
            return
        source = ReleaseTool.of(self.context, self.product).bootstrap_source(self.product.app, XcodeTarget.RELEASE_PROFILE)
        self.tree.write_bytes(AppleProject.BOOTSTRAP, source, ReleaseTool.BOOTSTRAP_MODE)

    def app_clip(self) -> AppClip | None:
        """The App Clip of the `appVariant` contribution of a plugin, or none."""
        variants = self.project.of_type(CoreContributions.APP_VARIANT)
        if not variants:
            return None
        clip = AppClip(variants[0], str(self.project.minimum_system_version.value))
        clip.check_content(self.product.package)
        return clip

    def write_clip(self, clip: AppClip, info: Mapping[str, object]) -> None:
        """Writes the package or the protected release of the App Clip with the content it keeps, its Info.plist and its entitlements."""
        source = ReleasePackage.of(self.product).of_variant(AppClip.VARIANT, clip.content)
        self.write_content(AppClip.PACKAGE, source, None)
        self.tree.write_bytes(AppClip.INFO_PLIST, PropertyLists.dumps(clip.info_plist(info)))
        self.tree.write_bytes(AppClip.ENTITLEMENTS, PropertyLists.dumps(clip.entitlements(self.app_groups())))

    @staticmethod
    def origin(contribution: MergedContribution) -> str:
        return " and ".join(f'"{owner}" at `{origin}`' for owner, origin in zip(contribution.owners, contribution.origins, strict=True))

    def contributed(self, kind: str) -> list[tuple[str, Mapping[str, object]]]:
        """The merged values of a dictionary contribution as one layer with the origins of all its owners, or no layer."""
        return [(AppleProject.origin(contribution), contribution.fields["values"]) for contribution in self.project.of_type(kind)]

    def url_schemes(self) -> list[tuple[str, Mapping[str, object]]]:
        """The URL types of the `urlScheme` contributions, one layer of `CFBundleURLTypes` for each scheme, named after the bundle identifier and the scheme."""
        layers = []
        for contribution in self.project.of_type(CoreContributions.URL_SCHEME):
            scheme = str(contribution.field("scheme"))
            url_type = {"CFBundleURLName": f"$(HAYLEN_BUNDLE_IDENTIFIER).{scheme}", "CFBundleURLSchemes": [scheme]}
            layers.append((AppleProject.origin(contribution), {"CFBundleURLTypes": [url_type]}))
        return layers

    def file_types(self) -> list[tuple[str, Mapping[str, object]]]:
        """The document types and the type declarations of the `fileType` contributions, one layer for each type, which declares the type as exported when the app owns it and as imported otherwise. On iOS, iPadOS and visionOS the system copies each file into the folder `Documents/Inbox` of the app, which then needs no access to the file in place, while an app of the Mac opens the file itself, which Xcode asks of it."""
        layers: list[tuple[str, Mapping[str, object]]] = []
        for contribution in self.project.of_type(CoreContributions.FILE_TYPE):
            file_type = FileType.read(contribution)
            document = {
                "CFBundleTypeName": file_type.name,
                "CFBundleTypeRole": "Editor" if file_type.editor else "Viewer",
                "LSItemContentTypes": [file_type.identifier],
                "LSHandlerRank": "Owner" if file_type.owned else "Alternate",
            }
            tags = {"public.filename-extension": [extension.removeprefix(".") for extension in file_type.extensions], "public.mime-type": list(file_type.mime_types)}
            declaration = {"UTTypeIdentifier": file_type.identifier, "UTTypeDescription": file_type.name, "UTTypeConformsTo": ["public.data"], "UTTypeTagSpecification": tags}
            declarations = "UTExportedTypeDeclarations" if file_type.owned else "UTImportedTypeDeclarations"
            values: dict[str, object] = {"CFBundleDocumentTypes": [document], declarations: [declaration]}
            if self.target.name not in AppleProject.OPENS_IN_PLACE:
                values["LSSupportsOpeningDocumentsInPlace"] = False
            layers.append((AppleProject.origin(contribution), values))
        return layers

    def write_info_plist(self, template: Path) -> dict:
        """Writes the Info.plist of the app target: the one of the template, or the one that `files` gives, with the keys of the engine, the scenes of the `apple.scene` contributions in the scene manifest, the URL types of the `urlScheme` contributions, the document types of the `fileType` contributions and the `apple.infoPlist` keys of the plugins and the app. The keys of the template that `InfoPlistKeys.FIXED` names hold their values, and its other keys are defaults that the plugins and the app replace."""
        values = PropertyLists.read(template)
        fixed = {key: value for key, value in values.items() if key in InfoPlistKeys.FIXED}
        base = (f"the Info.plist `{Repository.shown(template)}`", fixed)
        engine = (f"the engine from `{self.product.app.origin}`", InfoPlistKeys.of(self.product.app, self.target))
        scenes = AppleScenes.layers(self.project.of_type(AppleContributions.SCENE))
        schemes = self.url_schemes()
        files = self.file_types()
        joined = PropertyLists.join([base, engine, *scenes, *schemes, *files, *self.contributed(AppleContributions.INFO_PLIST)], f'the Info.plist of "{self.target.name}"')
        for key, value in values.items():
            joined.setdefault(key, value)
        self.tree.write_bytes(AppleProject.INFO_PLIST, PropertyLists.dumps(joined))
        return joined

    def plugin_list(self) -> bytes:
        """The list of the plugins whose class or scenes the runtime of the platform loads while the app launches, with the class of each one, where it has one, and its scenes."""
        classes = AppleProject.plugin_classes(self.project.plugins)
        scenes: dict[str, list[dict[str, object]]] = {}
        for scene in self.project.of_type(AppleContributions.SCENE):
            scenes.setdefault(scene.owners[0], []).append({key: scene.fields[key] for key in ("role", "delegateClass", "sceneClass")})
        parts: dict[str, dict[str, object]] = {}
        for plugin in self.project.plugins:
            if plugin.id not in classes and plugin.id not in scenes:
                continue
            named = {"class": classes[plugin.id]} if plugin.id in classes else {}
            parts[plugin.id] = {**named, "scenes": scenes.get(plugin.id, [])}
        return PluginList.encode(self.project.plugins, parts)

    @staticmethod
    def plugin_classes(plugins: tuple[ResolvedPlugin, ...]) -> dict[str, str]:
        """The class that the Apple part of each plugin names, by the id of the plugin."""
        classes = {}
        for plugin in plugins:
            part = plugin.part(PluginPart.APPLE)
            plugin_class = None if part is None else part.field("class")
            if plugin_class is not None:
                classes[plugin.id] = plugin_class
        return classes

    def write_entitlements(self, clip: AppClip | None) -> bool:
        """Writes the entitlements that the plugins and the app contribute, with the application groups of `storage.appGroups` and the App Clip of the app, and returns whether the app has any."""
        named = [clip.app_entitlements()] if clip is not None else []
        joined = PropertyLists.join([*self.app_groups(), *named, *self.contributed(AppleContributions.ENTITLEMENTS)], f'the entitlements of "{self.target.name}"')
        if not joined:
            return False
        self.tree.write_bytes(AppleProject.ENTITLEMENTS, PropertyLists.dumps(joined))
        return True

    def app_groups(self) -> list[tuple[str, Mapping[str, object]]]:
        """The layer of the entitlements of the app, its App Clip and its watch app with the application groups of `storage.appGroups`, none for an app without groups."""
        groups = self.product.app.app_groups
        return [(f'"storage.appGroups" at `{self.product.app.origin}`', {AppleProject.APPLICATION_GROUPS: list(groups)})] if groups else []

    def write_privacy(self) -> None:
        engine = (f"the engine SDK `{Repository.shown(self.sdk.manifest.folder)}`", PropertyLists.read(self.sdk.file(AppleSdkFiles.PRIVACY)))
        merged = PrivacyManifest.merge([engine, *self.contributed(AppleContributions.PRIVACY)])
        self.tree.write_bytes(AppleProject.PRIVACY, PropertyLists.dumps(merged))

    @staticmethod
    def product_name(app: AppManifest) -> str:
        """The name of the bundle and the executable of an app, its name with a dash for each slash, which separates folders."""
        return app.name.replace("/", "-")

    @staticmethod
    def identity(app: AppManifest) -> dict[str, str]:
        """The build settings of the identity of an app."""
        return {
            "HAYLEN_PRODUCT_NAME": AppleProject.product_name(app),
            "HAYLEN_DISPLAY_NAME": app.name,
            "HAYLEN_BUNDLE_IDENTIFIER": app.identifier,
            "MARKETING_VERSION": app.version,
            "CURRENT_PROJECT_VERSION": str(app.build),
        }

    def xcconfig(self) -> str:
        """The settings of the identity of the app, which every target of the project and the values of plugins name as `$(NAME)`."""
        # Two slashes start a comment in this file, so an empty setting stands after each slash of a name.
        settings = {name: value.replace("/", "/$()") for name, value in AppleProject.identity(self.product.app).items()}
        lines = [
            "// Written by the Apple backend with the identity of the app from `haylen.json`, which every target of the project takes.",
            *(f"{name} = {value}" for name, value in settings.items()),
            "",
        ]
        return "\n".join(lines)

    @staticmethod
    def listed_path(path: Path) -> str:
        """A path in a list of build settings, which Xcode splits at every space that no quotes hold, so a folder whose name holds a space stays one path."""
        return f'"{path}"'

    def settings(self, native: AppleNativeLibraries.Placement, entitlements: bool) -> dict:
        """The build settings of the app target, with the `buildSettings` of the `apple` section of `haylen.json` joined over them."""
        target = self.target
        architectures = " ".join(project.target.architecture for project in self.product.projects)
        sdk_settings = json.loads(self.sdk.file(AppleSdkFiles.SETTINGS).read_text(encoding="utf-8"))
        definitions = list(self.product.app.cpp.definitions) if self.product.app.cpp else []
        settings: dict[str, object] = {
            "PRODUCT_NAME": "$(HAYLEN_PRODUCT_NAME)",
            "PRODUCT_BUNDLE_IDENTIFIER": "$(HAYLEN_BUNDLE_IDENTIFIER)",
            "PRODUCT_MODULE_NAME": AppleProject.MODULE,
            "INFOPLIST_FILE": self.in_project(AppleProject.INFO_PLIST),
            "GENERATE_INFOPLIST_FILE": "NO",
            "CLANG_CXX_LANGUAGE_STANDARD": "c++20",
            "CLANG_ENABLE_OBJC_ARC": "YES",
            "DEAD_CODE_STRIPPING": "YES",
            "SWIFT_OBJC_BRIDGING_HEADER": self.in_project(AppleProject.BRIDGING_HEADER),
            "ASSETCATALOG_COMPILER_APPICON_NAME": "app-icon",
            "ARCHS": architectures,
            "ONLY_ACTIVE_ARCH": "NO",
            "GCC_PREPROCESSOR_DEFINITIONS": ["$(inherited)", *definitions],
            "OTHER_CFLAGS": ["$(inherited)", *sdk_settings["compileOptions"]],
        }
        if entitlements:
            settings["CODE_SIGN_ENTITLEMENTS"] = self.in_project(AppleProject.ENTITLEMENTS)
        family = IosDevices.device_family(self.product.app, target)
        if family:
            settings["TARGETED_DEVICE_FAMILY"] = family
        if target.folder == "ios":
            settings["SUPPORTS_MACCATALYST"] = "YES" if target.name == "catalyst" else "NO"
            settings["DERIVE_MACCATALYST_PRODUCT_BUNDLE_IDENTIFIER"] = "NO"
        if target.folder == "macos":
            settings["ENABLE_HARDENED_RUNTIME"] = "YES"
        spaces = ImmersiveSpaces.conditions(self.product.app, target)
        if spaces:
            settings["SWIFT_ACTIVE_COMPILATION_CONDITIONS"] = ["$(inherited)", *spaces]
        if self.product.app.cpp is not None:
            settings["HEADER_SEARCH_PATHS"] = ["$(inherited)", *(AppleProject.listed_path(path) for path in self.product.app.cpp.include_directories)]
        if native.linked:
            # The static native libraries link by their paths, since they are no libraries of the search paths.
            settings["OTHER_LDFLAGS"] = ["$(inherited)", *(AppleProject.listed_path(path) for path in native.linked)]
        if self.project.of_type(AppleContributions.BUILD_SCRIPT):
            # The scripts of plugins read files of the build that the sandbox of scripts would need listed one by one.
            settings["ENABLE_USER_SCRIPT_SANDBOXING"] = "NO"

        settings |= self.signing()
        return AppleBuildSettings.join(settings, self.owned_settings(settings, entitlements), self.given_settings(), self.product.app.origin)

    def signing(self) -> dict[str, str]:
        """The settings that sign the app, its App Clip, its watch app and its app extensions: automatically with the team of the app on devices, and ad hoc on simulators and this Mac."""
        if self.target.device:
            return {"CODE_SIGN_STYLE": "Automatic", "DEVELOPMENT_TEAM": self.team()}
        return {"CODE_SIGN_IDENTITY": "-"}

    def given_settings(self) -> dict[str, object]:
        return dict(Frozen.thaw(self.project.setting(AppleContributions.APPLE_SECTION, "buildSettings", {})))

    def owned_settings(self, settings: Mapping[str, object], entitlements: bool) -> dict[str, AppleBuildSettings.Owned]:
        """The settings whose values another owner settles, with their values and owners, which a setting of the app may repeat but not contradict."""
        app = self.product.app
        target = self.target
        command = 'the target, or "--architecture" of the command,'
        minimum = self.project.minimum_system_version
        owned = {
            "ARCHS": AppleBuildSettings.Owned(str(settings["ARCHS"]), command, words=True),
            "EXCLUDED_ARCHS": AppleBuildSettings.Owned("", command, words=True),
            "ONLY_ACTIVE_ARCH": AppleBuildSettings.Owned("NO", command),
            "SDKROOT": AppleBuildSettings.Owned(AppleProject.SDKROOTS[target.xcode_platform], f'the target "{target.name}"'),
            "SUPPORTS_MACCATALYST": AppleBuildSettings.Owned(str(settings.get("SUPPORTS_MACCATALYST", "NO")), f'the target "{target.name}"'),
            "TARGETED_DEVICE_FAMILY": AppleBuildSettings.Owned(str(settings.get("TARGETED_DEVICE_FAMILY", "")), self.family_owner(), words=True),
            AppleProject.DEPLOYMENT_TARGETS[target.xcode_platform]: AppleBuildSettings.Owned(str(minimum.value), f"the oldest system version from {minimum.origin}"),
            "PRODUCT_NAME": AppleBuildSettings.Owned(AppleProject.product_name(app), f'"name" of `{app.origin}`'),
            "PRODUCT_BUNDLE_IDENTIFIER": AppleBuildSettings.Owned(app.identifier, f'"identifier" of `{app.origin}`'),
            "MARKETING_VERSION": AppleBuildSettings.Owned(app.version, f'"version" of `{app.origin}`'),
            "CURRENT_PROJECT_VERSION": AppleBuildSettings.Owned(str(app.build), f'"build" of `{app.origin}`'),
            "INFOPLIST_FILE": AppleBuildSettings.Owned(str(settings["INFOPLIST_FILE"]), 'the Info.plist that joins the template, the engine, the plugins and the "infoPlist" of the app'),
            "GENERATE_INFOPLIST_FILE": AppleBuildSettings.Owned("NO", 'the Info.plist that joins the template, the engine, the plugins and the "infoPlist" of the app'),
            "CODE_SIGN_ENTITLEMENTS": AppleBuildSettings.Owned(
                self.in_project(AppleProject.ENTITLEMENTS) if entitlements else "", 'the entitlements that join the plugins and the "entitlements" of the app'
            ),
        }
        team = self.named_team()
        if team is not None:
            owned["DEVELOPMENT_TEAM"] = AppleBuildSettings.Owned(team, f'"platforms.apple.team" of `{app.origin}`')
        return owned

    def family_owner(self) -> str:
        if self.target.folder == "ios":
            return f'"platforms.ios.devices" of `{self.product.app.origin}`'
        return f'the target "{self.target.name}"'

    def named_team(self) -> str | None:
        team = self.project.setting(AppleContributions.APPLE_SECTION, "team")
        return str(team) if team else None

    def team(self) -> str:
        """The development team that signs the apps of devices: the `team` of the `apple` section of `haylen.json`, or the `DEVELOPMENT_TEAM` of its `buildSettings`, or else the team of this machine that the variable `HAYLEN_APPLE_TEAM` names, such as in continuous integration."""
        team = self.named_team() or self.given_settings().get("DEVELOPMENT_TEAM") or self.context.environment.get("HAYLEN_APPLE_TEAM")
        if not team:
            raise InvalidManifestError(
                f'The apps of "{self.target.name}" are signed with a development team. Name it in "platforms.apple.team" of `{self.product.app.origin}`, or in the variable "HAYLEN_APPLE_TEAM".',
                origin=self.product.app.origin,
            )
        return str(team)

    def provisioning(self) -> XcodeProvisioning:
        """What Xcode may change in the account of the team while it signs the app, which the `provisioning` of the `apple` section of `haylen.json` and the environment choose."""
        return XcodeProvisioning(self.context, self.project.setting(AppleContributions.APPLE_SECTION, "provisioning"))

    def sources(self, package: str, info_plist: str, entitlements: str | None) -> list[dict]:
        """The sources of the app or its App Clip, which compile the same code and carry the package, the Info.plist and the entitlements that the project names for each."""
        sources: list[dict] = [
            {"path": self.in_project("main.m")},
            {"path": self.in_project(AppleProject.BOOTSTRAP)},
            {"path": self.in_project(EnginePartList.FILE)},
            {"path": self.in_project(LinkedLibraryList.FILE)},
            {"path": self.in_project(AppleSdkFiles.SWIFT_HELPERS_NAME)},
            {"path": self.in_project(AppleProject.BRIDGING_HEADER)},
            {"path": self.in_project(info_plist), "buildPhase": "none"},
            {"path": self.in_project(AppleProject.PRIVACY), "buildPhase": "resources"},
            {"path": self.in_project(PluginList.FILE), "buildPhase": "resources"},
            {"path": self.in_project("Assets.xcassets")},
            {"path": self.in_project(package), "type": "folder", "buildPhase": "resources"},
        ]
        if self.target.launch_screen:
            sources += [{"path": self.in_project("LaunchScreen.storyboard")}, {"path": self.in_project(SplashCatalog.FOLDER)}]
        if entitlements is not None:
            sources.append({"path": self.in_project(entitlements), "buildPhase": "none"})

        for plugin in self.project.plugins:
            part = plugin.part(PluginPart.APPLE)
            if part is not None and part.field("sources") is not None:
                sources.append(AppleProject.source(plugin.folder / str(part.field("sources")), "Plugins", plugin.id))
        bundled: dict[str, str] = {}
        for contribution in self.project.of_type(AppleContributions.RESOURCE):
            path = self.resource(contribution)
            owner = contribution.owners[0]
            if path.name == PluginList.FILE:
                raise InvalidContributionError(f'The plugin "{owner}" places "{path.name}" at the root of the app bundle, where the app keeps the list of its plugins. Rename the file of the plugin.')
            if path.name in bundled:
                raise InvalidContributionError(
                    f'The plugins "{bundled[path.name]}" and "{owner}" both place "{path.name}" at the root of the app bundle. Keep only one of them, or rename the file in one.'
                )
            bundled[path.name] = owner
            sources.append({"path": str(path), "buildPhase": "resources", "group": "Plugins"})
        taken = {name: f'the plugin "{owner}"' for name, owner in bundled.items()} | {PluginList.FILE: "the app", AppleProject.PACKAGE: "the app"}
        sources += self.product_files.sources(taken)
        if self.product.app.cpp is not None:
            sources += [AppleProject.source(path, "App", None) for path in self.product.app.cpp.sources]
        return sources

    @staticmethod
    def source(path: Path, group: str, name: str | None) -> dict:
        """A folder or file of sources outside the project, which a folder that Xcode synchronizes brings with every file it holds when it builds."""
        source: dict = {"path": str(path), "group": group}
        if path.is_dir():
            source["type"] = "syncedFolder"
        if name is not None:
            source["name"] = name
        return source

    def resource(self, contribution: MergedContribution) -> Path:
        """The file of a resource of a plugin: a file of the plugin, or a file of the app that a `file` parameter of the plugin names."""
        value = str(contribution.fields["file"])
        plugin = next(plugin for plugin in self.project.plugins if plugin.id == contribution.owners[0])
        names_file = any(parameter.type == "file" and plugin.parameters.get(name) == value for name, parameter in plugin.manifest.parameters.items())
        path = (self.product.app.folder if names_file else contribution.folders[0]) / value
        if not path.exists():
            raise InvalidContributionError(f'The resource of the plugin "{plugin.id}" at `{contribution.origins[0]}` names `{Repository.shown(path)}`, which does not exist.')
        return path

    def dependencies(self, native: AppleNativeLibraries.Placement, extensions: Mapping[str, dict]) -> list[dict]:
        sdk_settings = json.loads(self.sdk.file(AppleSdkFiles.SETTINGS).read_text(encoding="utf-8"))
        engine = list(sdk_settings["frameworks"][self.target.frameworks])
        dependencies: list[dict] = [{"framework": str(self.sdk.file(AppleSdkFiles.FRAMEWORK)), "embed": False}]
        if self.product.app.runs_lua:
            dependencies.append({"framework": str(self.sdk.file(AppleSdkFiles.LUA)), "embed": False})
        plugin_frameworks = [str(contribution.fields["name"]) for contribution in self.project.of_type(AppleContributions.FRAMEWORK)]
        dependencies += [{"sdk": name} for name in dict.fromkeys([*engine, *plugin_frameworks])]

        dependencies += self.product_files.dependencies()

        for contribution in self.project.of_type(AppleContributions.SWIFT_PACKAGE):
            dependencies += [{"package": str(contribution.fields["name"]), "product": str(product)} for product in contribution.fields["products"]]
        dependencies += [{"framework": str(path), "embed": True, "link": False, "codeSign": True} for path in native.embedded]
        # The watch app embeds its own widgets, so the app embeds the watch app alone among the targets of the companion.
        dependencies += [{"target": name, "embed": True} for name, spec in extensions.items() if spec["platform"] != "watchOS" or spec["type"] == "application"]
        return dependencies

    def packages(self) -> dict[str, dict]:
        """The Swift packages of the plugins by their names, which Swift Package Manager of Xcode resolves at their exact versions."""
        packages: dict[str, dict] = {}
        owners: dict[str, str] = {}
        for contribution in self.project.of_type(AppleContributions.SWIFT_PACKAGE):
            name = str(contribution.fields["name"])
            declared = {"url": str(contribution.fields["url"]), "exactVersion": str(contribution.fields["exactVersion"])}
            if name in packages and packages[name] != declared:
                raise InvalidContributionError(
                    f'The plugins "{owners[name]}" and "{contribution.owners[0]}" name two Swift packages "{name}" of different addresses. Use versions of the plugins that agree on the package.'
                )
            packages[name] = declared
            owners.setdefault(name, contribution.owners[0])
        return packages

    def spec(self, entitlements: bool, native: AppleNativeLibraries.Placement, extensions: Mapping[str, dict], clip: AppClip | None) -> dict:
        settings = self.settings(native, entitlements)
        config = {"Debug": self.in_project(AppleProject.CONFIG), "Release": self.in_project(AppleProject.CONFIG)}
        scripts = [Frozen.thaw(contribution.fields) for contribution in self.project.of_type(AppleContributions.BUILD_SCRIPT)]
        app: dict = {
            "type": "application",
            "platform": self.target.xcode_platform,
            "configFiles": config,
            "sources": self.sources(AppleProject.PACKAGE, AppleProject.INFO_PLIST, AppleProject.ENTITLEMENTS if entitlements else None),
            "dependencies": self.dependencies(native, extensions),
            "settings": {"base": settings},
            "scheme": {},
        }
        if scripts:
            app["postBuildScripts"] = scripts
        targets = {AppleProject.TARGET: app, **extensions}

        # The App Clip compiles the code of the app with the frameworks and packages of the app, and holds no app extension and no watch app.
        if clip is not None:
            clip_settings = clip.settings(settings, self.in_project(AppClip.INFO_PLIST), self.in_project(AppClip.ENTITLEMENTS))
            targets[AppClip.TARGET] = {
                "type": "application.on-demand-install-capable",
                "platform": self.target.xcode_platform,
                "deploymentTarget": clip.minimum,
                "configFiles": config,
                "sources": self.sources(AppClip.PACKAGE, AppClip.INFO_PLIST, AppClip.ENTITLEMENTS),
                "dependencies": self.dependencies(native, {}),
                "settings": {"base": clip_settings},
            }
            if scripts:
                targets[AppClip.TARGET]["postBuildScripts"] = scripts
            app["dependencies"].append({"target": AppClip.TARGET, "embed": True})
        spec: dict = {
            "name": "App",
            "options": {"deploymentTarget": {self.target.xcode_platform: str(self.project.minimum_system_version.value)}},
            # Every target, the app, its App Clip, the app extensions of the plugins and the watch app alike, compiles its Swift in the Swift 6 language mode, with its checks of data races, and ships without symbols in a release.
            "settings": {"base": {"SWIFT_VERSION": "6.0"}, "configs": {"Release": dict(AppleBuildSettings.RELEASE)}},
            "targets": targets,
        }
        packages = self.packages()
        if packages:
            spec["packages"] = packages
        return spec
