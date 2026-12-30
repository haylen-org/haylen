import json
import re
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path
from types import MappingProxyType

from haylen.cmake.cmake_tree import CMakeTree
from haylen.content.protected_release import ProtectedRelease
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.java_package import JavaPackage
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.native.prefix_maps import PrefixMaps
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.product_inputs import ProductInputs
from haylen.platforms.android.android_asset_packs import AndroidAssetPacks
from haylen.platforms.android.android_automotive_app import AndroidAutomotiveApp
from haylen.platforms.android.android_companion import AndroidCompanion
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_form_factor import AndroidFormFactor
from haylen.platforms.android.android_icon import AndroidIcon
from haylen.platforms.android.android_languages import AndroidLanguages
from haylen.platforms.android.android_manifest_file import AndroidManifestFile
from haylen.platforms.android.android_native_build import AndroidNativeBuild
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.platforms.android.android_plugin_parts import AndroidPluginParts
from haylen.platforms.android.android_product_files import AndroidProductFiles
from haylen.platforms.android.android_splash import AndroidSplash
from haylen.platforms.android.android_template import AndroidTemplate
from haylen.platforms.android.android_verification import AndroidVerification
from haylen.platforms.android.java_properties import JavaProperties
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.gradle import Gradle


class AndroidProject:
    """The Gradle project of an Android app, which a preparation generates whole from the template, `haylen.json`, the plugins and the engine SDK, into the folder `project` of the product, with the Wear OS module of a companion next to the app module. The developer customizes it only through `platforms.android` of `haylen.json` and the files of the app that its `files` name, so the project is disposable and the same inputs give the same files. The build outputs of Gradle and of its native build go to the folder `build` of the product, outside the project."""

    # The application id of Android, which also names the package of the app, takes letters, digits and underscores in each part.
    APPLICATION_ID = re.compile(r"[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)+")
    PACKAGE_INDEX = "haylen-package-index.json"
    ENGINE_LIBRARY = "haylen"
    LINKS_LIBRARY = "haylen-links"
    LOCAL_PROPERTIES = "local.properties"

    @dataclass(frozen=True)
    class Release:
        """The protected release that a release build ships, with the bootstrap that its library compiles in and the files of its app domain, which stay in the base module."""

        release: ProtectedRelease
        bootstrap: bytes
        kept: tuple[str, ...]

    def __init__(self, product: ResolvedProduct, folders: ProductFolders, sdk: Path, cmake: Path, icon: Mapping[str, bytes | Path] = MappingProxyType({})) -> None:
        self.product = product
        self.folders = folders
        self.sdk = sdk
        self.cmake = cmake
        self.icon = icon
        self.native = AndroidNativeBuild.of(product)
        self.plugins = AndroidPluginParts.of(product)
        self.companion = AndroidCompanion.of(product)

    @staticmethod
    def release(context: ToolingContext, product: ResolvedProduct) -> AndroidProject.Release:
        """Builds the protected release of a release build with the bootstrap that its library compiles in. A release too large for the base module of Google Play keeps the files of its app domain there."""
        releases = ReleaseTool.of(context, product)
        source = ReleasePackage.of(product)
        release = releases.build(source, AndroidPlatform.RELEASE_PROFILE, product.request.previous_release)
        bootstrap = releases.bootstrap_source(product.app, AndroidPlatform.RELEASE_PROFILE)
        kept: tuple[str, ...] = ()
        if ProtectedRelease.size(release.shipped) > AndroidAssetPacks.BASE_RELEASE_LIMIT:
            kept = releases.start(source, release).files
            context.terminal.info("The protected release is larger than the share of the base module of Google Play that the app leaves it, so its content shards go into install-time asset packs.")
        return AndroidProject.Release(release, bootstrap, kept)

    def write(self, tree: GeneratedTree, release: AndroidProject.Release | None) -> AndroidAssetPacks:
        """Writes every file of the project into the tree and returns the asset packs it holds."""
        AndroidProject.check_identifier(self.product)
        self.product.require_open_xr()
        files: dict[str, bytes | Path] = {}
        if release is None:
            packs = AndroidAssetPacks({}, {})
            package = self.product.package.files()
            files |= {f"{AndroidNativeBuild.PACKAGE}/{path}": source for path, source in package.items()}
            # Android cannot list asset folders recursively, so the runtime reads the files of the package from this index.
            files[f"{AndroidNativeBuild.PACKAGE}/{AndroidProject.PACKAGE_INDEX}"] = json.dumps(sorted(package)).encode()
        else:
            content_packs = tuple(sorted({str(rule["pack"]) for rule in self.product.app.section("content").get("delivery", ()) if "pack" in rule}))
            packs = AndroidAssetPacks.plan(release.release.shipped, release.kept, release.release.packs, self.plugins.pack_delivery, content_packs)
            files |= packs.files
            files[AndroidNativeBuild.BOOTSTRAP] = release.bootstrap

        for relative in AndroidTemplate.project_files():
            files[relative] = self.render(relative, packs).encode()
        files[AndroidProject.LOCAL_PROPERTIES] = self.local_properties().encode()
        files |= AndroidSplash.files(self.product.app)
        if self.icon:
            files = {relative: content for relative, content in files.items() if relative not in AndroidIcon.REPLACED} | self.icon
        files |= AndroidLanguages.files(self.product.app)
        files |= AndroidAutomotiveApp.files(self.product)
        files[AndroidNativeBuild.CMAKE_LISTS] = self.native.cmake_lists(release is not None, PrefixMaps.of(self.product, self.folders)).encode()
        files[AndroidNativeBuild.PLUGINS] = EnginePartList.source(self.product.primary.engine_parts, self.product.primary.built_in_plugins, self.product.app).encode()
        files[AndroidNativeBuild.LINKED_LIBRARIES] = LinkedLibraryList.source({}).encode()
        files[AndroidVerification.FILE] = AndroidVerification.of(AndroidCompanion.with_modules(self.product, self.plugins.modules)).text().encode()
        files |= self.native.prebuilt_files()
        for destination, source in AndroidProductFiles.files(self.product).items():
            if destination in files:
                raise InvalidManifestError(f'A plugin places "{destination}" in the Android project, which a native library of the app or another plugin places too. Give one of them another name.')
            files[destination] = source
        companion = self.companion.files(self.icon, self.overrides()) if self.companion is not None else {}
        for destination, source in (self.plugins.files() | companion).items():
            if destination in files:
                raise InvalidContributionError(f'A plugin places "{destination}" in the Android project, which the project generates itself. Place the file at another path.')
            files[destination] = source
        files |= self.overrides()

        for relative, content in sorted(files.items()):
            if relative == AndroidNativeBuild.BOOTSTRAP:
                tree.write_bytes(relative, bytes(content), ReleaseTool.BOOTSTRAP_MODE)
            elif isinstance(content, Path):
                tree.copy(relative, content)
            else:
                tree.write_bytes(relative, content)
        return packs

    @staticmethod
    def check_identifier(product: ResolvedProduct) -> None:
        app = product.app
        if AndroidProject.APPLICATION_ID.fullmatch(app.identifier) is None:
            raise UnsupportedTargetError(
                f'The identifier "{app.identifier}" of `{app.origin}` is no application id of Android, whose parts take letters, digits and underscores and start with a letter. Use an identifier such as "com.example.game".',
                origin=app.origin,
            )
        word = JavaPackage.reserved_word(app.identifier)
        if word is not None:
            raise UnsupportedTargetError(
                f'The identifier "{app.identifier}" is also the Java package of the app on Android, and Java reserves the word "{word}". Name another in "identifier" of `{app.origin}`.',
                origin=app.origin,
            )

    @property
    def minimum_sdk(self) -> int:
        value = str(self.product.primary.minimum_system_version.value)
        if not value.isdigit():
            raise InvalidManifestError(
                f'The oldest Android of the app is "{value}", while Android names it by an API level, such as "27". It comes from {self.product.primary.minimum_system_version.origin}.'
            )
        return int(value)

    @property
    def target_sdk(self) -> int:
        """The API level that the app targets, which lies between the oldest API level of the app and the one that the engine compiles against."""
        app = self.product.app
        value = int(self.product.primary.setting(AndroidContributions.SECTION, "targetSdkVersion", AndroidContributions.TARGET_SDK))
        origin = self.product.primary.setting_origin(AndroidContributions.SECTION, "targetSdkVersion")
        if value < self.minimum_sdk:
            raise InvalidManifestError(
                f"The app targets API level {value}, from {origin}, while its oldest API level is {self.minimum_sdk}, from {self.product.primary.minimum_system_version.origin}. Target the oldest API level or a newer one.",
                origin=app.origin,
            )
        if value > AndroidContributions.COMPILE_SDK:
            raise InvalidManifestError(
                f"The app targets API level {value}, from {origin}, while the engine compiles against API level {AndroidContributions.COMPILE_SDK}. Target API level {AndroidContributions.COMPILE_SDK} or an older one.",
                origin=app.origin,
            )
        return value

    def gradle_properties(self) -> str:
        """The lines of `gradle.properties`: the properties of the backend with the `gradleProperties` of the app over them, which fails with both owners for a property that the engine needs and the app changes."""
        app = self.product.app
        fixed = {"android.useAndroidX": "true", "kotlin.project.persistent.dir": (self.folders.build / "kotlin").as_posix()}
        properties: dict[str, str] = {"org.gradle.jvmargs": "-Xmx4g -Dfile.encoding=UTF-8", "org.gradle.configuration-cache": "true", **fixed}
        given = {name: str(value).lower() if isinstance(value, bool) else str(value) for name, value in self.product.primary.setting(AndroidContributions.SECTION, "gradleProperties", {}).items()}
        problems = [
            f'The key "platforms.android.gradleProperties.{name}" is "{value}", while the Android backend gives "{fixed[name]}".'
            for name, value in given.items()
            if name in fixed and value != fixed[name]
        ]
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The Gradle properties of `{app.origin}` contradict the values that the engine needs. Remove the keys, or make them agree:\n{lines}", origin=app.origin)
        properties |= given
        return "\n".join(JavaProperties.line(name, value) for name, value in properties.items())

    @property
    def maven(self) -> Path:
        """The local Maven repository of the Android libraries of the engine, which every ABI of the product takes from one SDK, since the `haylen` library carries the player of every ABI."""
        folders = {project.sdk.manifest.folder for project in self.product.projects}
        if len(folders) > 1:
            names = ", ".join(f"`{Repository.shown(folder)}`" for folder in sorted(folders))
            raise IncompatibleSdkError(
                f'The ABIs of the app come from the SDKs {names}, while an Android app takes every ABI from one SDK. Build the ABIs into one SDK with "haylen sdk build --target android".'
            )
        return self.product.primary.sdk.manifest.file(AndroidPlatform.MAVEN_FILE)

    def render(self, relative: str, packs: AndroidAssetPacks) -> str:
        if relative == AndroidManifestFile.PATH:
            return AndroidManifestFile.render(self.product, AndroidNativeBuild.APP_LIBRARY)
        return AndroidTemplate.render(AndroidTemplate.PROJECT / relative, self.tokens(packs))

    def tokens(self, packs: AndroidAssetPacks) -> dict[str, str]:
        app = self.product.app
        kotlin = AndroidTemplate.kotlin
        repositories = "\n".join(f"        maven {{ url = uri({kotlin(url)}) }}" for url in self.plugins.repositories)
        modules = [f"{AndroidPluginParts.MODULES}/{identifier}" for identifier, _ in self.plugins.modules]
        modules += [f"{AndroidAssetPacks.FOLDER}/{name}" for name in packs.deliveries]
        if self.companion is not None:
            modules.append(self.companion.folder)
        included = "\n".join(f"include({kotlin(AndroidTemplate.module(folder))})" for folder in modules)
        return {
            "ENGINE_REPOSITORY": kotlin(self.maven.as_posix()),
            "ENGINE_VERSION": kotlin(self.product.primary.sdk.manifest.engine_version),
            "BUILD_DIRECTORY": kotlin((self.folders.build / "gradle").as_posix()),
            "REPOSITORIES": repositories,
            "MODULES": included,
            "GRADLE_PLUGINS": "\n".join(f"        classpath({kotlin(f'{identifier}:{identifier}.gradle.plugin:{version}')})" for identifier, version in self.plugins.gradle_plugins),
            "GRADLE_VERSION": Gradle.VERSION,
            "ANDROID_GRADLE_PLUGIN": AndroidContributions.version("androidGradlePlugin"),
            "KOTLIN": AndroidContributions.version("kotlin"),
            "GRADLE_SHA256": Gradle.SHA256,
            "NAMESPACE": kotlin(app.identifier),
            "NDK_VERSION": kotlin(AndroidNdk.VERSION),
            "IDENTIFIER": kotlin(app.identifier),
            "MINIMUM_SDK": str(self.minimum_sdk),
            "COMPILE_SDK": str(AndroidContributions.COMPILE_SDK),
            "COMPILE_SDK_MINOR": str(AndroidContributions.COMPILE_SDK_MINOR),
            "TARGET_SDK": str(self.target_sdk),
            "MINIFY": "true" if self.product.primary.setting(AndroidContributions.SECTION, "minify", True) else "false",
            "PROPERTIES": self.gradle_properties(),
            "VERSION_CODE": str(AndroidFormFactor.of(self.product).version_code(app)),
            "VERSION_NAME": kotlin(app.version),
            "PLACEHOLDERS": self.placeholders(),
            "ABIS": ", ".join(kotlin(abi) for abi in self.native.abis),
            "NATIVE_ARGUMENTS": self.native_arguments(),
            "NATIVE_BUILD": self.native_build(),
            "ASSET_PACKS": AndroidProject.asset_packs(packs),
            "DESUGARING": self.desugaring(),
            "DEPENDENCIES": self.dependencies(),
            "APPLIED_PLUGINS": "".join(f"\napply(plugin = {kotlin(identifier)})" for identifier, _ in self.plugins.gradle_plugins),
        }

    def placeholders(self) -> str:
        if not self.plugins.placeholders:
            return ""
        entries = [f"            {AndroidTemplate.kotlin(name)} to {AndroidTemplate.kotlin(value)}," for name, value in self.plugins.placeholders]
        lines = ["        // The manifests of the plugin modules read their values from placeholders.", "        manifestPlaceholders += mapOf(", *entries, "        )"]
        return "\n".join(lines)

    @staticmethod
    def asset_packs(packs: AndroidAssetPacks) -> str:
        if not packs.deliveries:
            return ""
        names = ", ".join(AndroidTemplate.kotlin(AndroidTemplate.module(f"{AndroidAssetPacks.FOLDER}/{name}")) for name in packs.deliveries)
        lines = ["", "    // The asset packs of the protected release, which install with the app or arrive from Google Play after the install.", f"    assetPacks += listOf({names})"]
        return "\n".join(lines)

    def native_arguments(self) -> str:
        targets = ", ".join(AndroidTemplate.kotlin(target) for target in self.native.targets)
        options = ", ".join(AndroidTemplate.kotlin(option) for option in ("-DANDROID_STL=c++_static", "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON", CMakeTree.WITHOUT_MODULE_SCAN))
        lines = [
            "        externalNativeBuild {",
            "            cmake {",
            f"                arguments += listOf({options})",
            f"                targets += listOf({targets})",
            "            }",
            "        }",
        ]
        return "\n".join(lines)

    def native_build(self) -> str:
        staging = AndroidTemplate.kotlin((self.folders.build / "cxx").as_posix())
        lines = [
            "",
            "    // The native code of the app compiles against the engine SDK of each ABI, with its build trees in the build folder of the app.",
            "    externalNativeBuild {",
            "        cmake {",
            f'            path = file("../{AndroidNativeBuild.CMAKE_LISTS}")',
            f"            buildStagingDirectory = file({staging})",
            "        }",
            "    }",
        ]
        return "\n".join(lines)

    def dependencies(self) -> str:
        version = self.product.primary.sdk.manifest.engine_version
        lines = [f'    implementation("dev.haylen:{AndroidProject.ENGINE_LIBRARY}:{version}")']
        # A build for watches follows their ambient mode through the `haylen-wear` library, which only it carries.
        lines += [f'    implementation("dev.haylen:{library}:{version}")' for library in AndroidFormFactor.of(self.product).libraries]
        # The link activity of the URL schemes and the types of files comes from the `haylen-links` library.
        if AndroidManifestFile.opens_app(self.product):
            lines.append(f'    implementation("dev.haylen:{AndroidProject.LINKS_LIBRARY}:{version}")')
        lines += [f"    implementation(project({AndroidTemplate.kotlin(AndroidPluginParts.module_path(identifier))}))" for identifier, _ in self.plugins.modules]
        if self.plugins.desugaring:
            library = f"com.android.tools:desugar_jdk_libs:{AndroidContributions.version('desugarJdkLibs')}"
            lines.append(f"    coreLibraryDesugaring({AndroidTemplate.kotlin(library)})")
        return "\n".join(lines)

    def desugaring(self) -> str:
        """Turns on the desugaring of the core library of Java when a plugin asks for it through its contribution."""
        if not self.plugins.desugaring:
            return ""
        return "\n        // A plugin of the app calls APIs of the core library of Java that older Android versions lack, which the desugaring brings.\n        isCoreLibraryDesugaringEnabled = true"

    def local_properties(self) -> str:
        """The Android SDK and the CMake of this machine, which the native build of Gradle takes instead of an older CMake of the Android SDK."""
        return "\n".join([JavaProperties.line("sdk.dir", self.sdk.as_posix()), JavaProperties.line("cmake.dir", self.cmake.as_posix()), ""])

    def overrides(self) -> dict[str, Path]:
        """The files of the app that `platforms.android.files` of `haylen.json` names, which replace the files of the template and of the preparation at their paths."""
        files: dict[str, Path] = {}
        named = Frozen.thaw(self.product.primary.setting(AndroidContributions.SECTION, "files", {}))
        for destination, source in named.items():
            path = self.product.app.folder / source
            if path.is_file():
                files[destination] = path
                continue
            for found in sorted(ProductInputs.folder("", path).values()):
                files[f"{destination}/{found.relative_to(path).as_posix()}"] = found
        return files
