import json
from functools import partial
from pathlib import Path
from types import MappingProxyType

from haylen.content.protected_release import ProtectedRelease
from haylen.content.release_entry import ReleaseEntry
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_kind import AppKind
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.plugin_part import PluginPart
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.native.elf_file import ElfFile
from haylen.native.machine_folders import MachineFolders
from haylen.native.symbol_resolution import SymbolResolution
from haylen.platforms.android.android_apk import AndroidApk
from haylen.platforms.android.android_asset_packs import AndroidAssetPacks
from haylen.platforms.android.android_companion import AndroidCompanion
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_form_factor import AndroidFormFactor
from haylen.platforms.android.android_gradle_build import AndroidGradleBuild
from haylen.platforms.android.android_library_check import AndroidLibraryCheck
from haylen.platforms.android.android_manifest_file import AndroidManifestFile
from haylen.platforms.android.android_module_manifest import AndroidModuleManifest
from haylen.platforms.android.android_native_build import AndroidNativeBuild
from haylen.platforms.android.android_native_methods import AndroidNativeMethods
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidVerifier:
    """Checks a built Android app against what the engine and every plugin need: the library that the activity loads and the native libraries for every ABI of the product, the JNI functions of every native method of the classes of the engine in the library that the activity loads, the system libraries that it needs, the merged manifest with the activity of the engine, the provider of plugins, what every plugin module declares and, in a build for watches or cars, the hardware of those devices that it requires with what their format adds, the identity, the version, the watch and the key of the Wear OS app of a companion, and in a release the protected release that the APK holds, its shards stored uncompressed and the asset packs of the bundle."""

    SOURCE = "android"
    # The JNI entry that loads the runtime, which registers the natives of the data views of Varn.
    LOAD_ENTRY = "JNI_OnLoad"
    LISTED_NATIVES = 3
    # The folder of a bundle where Gradle puts the debug information of the native libraries, which Google Play reads.
    BUNDLE_SYMBOLS = "BUNDLE-METADATA/com.android.tools.build.debugsymbols"
    # The meta-data through which an Android library of the engine names its class, which shows that the merged manifest holds the library.
    LIBRARY_MARKS = MappingProxyType({"haylen-wear": "dev.haylen.ambient"})

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def verify(self, product: BuildProduct) -> VerificationReport:
        resolved = product.prepared.product
        apk = AndroidApk(product.path)
        entries = apk.entries()
        checks = [*self.libraries(product, entries), *self.natives(product, apk, entries), *self.system_libraries(product, apk, entries), *self.manifest(product, apk)]
        form_factor = AndroidFormFactor.of(resolved)
        if form_factor.feature is not None:
            checks.append(self.devices(form_factor, apk))
        companion = AndroidCompanion.of(resolved)
        if companion is not None:
            checks.append(self.companion(product, companion, apk))
        if resolved.configuration is Configuration.RELEASE:
            checks += self.release(product, apk, entries)
            checks += self.symbols(product, apk, entries)
        return VerificationReport(checks=tuple(checks))

    def symbols(self, product: BuildProduct, apk: AndroidApk, entries: set[str]) -> list[VerificationCheck]:
        """Checks for every ABI of a release that the APK ships the library of the app stripped, that the library as it links, which the symbols of the product keep, resolves an address of the engine through its line tables, that a bundle carries its debug information to Google Play, and that none of them names a folder of this machine."""
        library = f"lib{AndroidNativeBuild.APP_LIBRARY}.so"
        bundle = AndroidGradleBuild.bundle(product.prepared)
        checks = AndroidVerifier.bundle_symbols(product, bundle) if bundle.is_file() else []
        for project in product.prepared.product.projects:
            abi = project.target.abi
            entry = f"lib/{abi}/{library}"
            if entry in entries:
                unstripped = ElfFile(apk.read(entry), f'"{entry}" of `{Repository.shown(product.path)}`').unstripped_sections()
                if unstripped:
                    listed = ", ".join(f'"{name}"' for name in unstripped[: AndroidVerifier.LISTED_NATIVES])
                    checks.append(
                        VerificationCheck.failed(
                            "stripped", f'The APK ships "{entry}" with the sections {listed}, which only the symbols of the build hold. Build the app again.', AndroidVerifier.SOURCE
                        )
                    )
            symbols = product.prepared.folders.symbols / abi / library
            checks.append(SymbolResolution.verify(ElfFile.read(symbols).engine_function(), symbols, AndroidVerifier.SOURCE))
        checks.append(self.machine_folders(product, apk, entries, bundle))
        return checks

    def machine_folders(self, product: BuildProduct, apk: AndroidApk, entries: set[str], bundle: Path) -> VerificationCheck:
        """Checks that the native libraries of the APK, the debug information that a bundle carries to Google Play and the symbols of the product name no folder of this machine, the Android SDK with its NDK among them."""
        shown = Repository.shown(product.path)
        shipped = [MachineFolders.Shipped(f'"{entry}" of `{shown}`', partial(apk.read, entry)) for entry in sorted(entries) if entry.startswith("lib/") and entry.endswith(".so")]
        if bundle.is_file():
            archive = AndroidApk(bundle)
            bundled = sorted(entry for entry in archive.entries() if entry.startswith(f"{AndroidVerifier.BUNDLE_SYMBOLS}/"))
            shipped += [MachineFolders.Shipped(f'"{entry}" of `{Repository.shown(bundle)}`', partial(archive.read, entry)) for entry in bundled]
        shipped += MachineFolders.Shipped.of_folder(product.prepared.folders.symbols)
        # The NDK lies in the Android SDK of the person, whose folder the compiles map as the toolchain.
        folders = MachineFolders.of(product.prepared, self.context.environment, [AndroidSdk(self.context.environment).folder])
        return MachineFolders.verify(shipped, folders, AndroidVerifier.SOURCE)

    @staticmethod
    def bundle_symbols(product: BuildProduct, bundle: Path) -> list[VerificationCheck]:
        """Checks that the bundle of a release carries the debug information of the library of the app for every ABI to Google Play."""
        library = f"lib{AndroidNativeBuild.APP_LIBRARY}.so"
        bundled = AndroidApk(bundle).entries()
        lacking = [project.target.abi for project in product.prepared.product.projects if f"{AndroidVerifier.BUNDLE_SYMBOLS}/{project.target.abi}/{library}.dbg" not in bundled]
        if lacking:
            listed = ", ".join(f'"{abi}"' for abi in lacking)
            detail = f'The bundle `{Repository.shown(bundle)}` carries no debug information of "{library}" for {listed}, so Google Play would show its crashes without the files and lines of the engine. Build the app again.'
            return [VerificationCheck.failed("bundleSymbols", detail, AndroidVerifier.SOURCE)]
        return [VerificationCheck.passed("bundleSymbols", f'The bundle carries the debug information of "{library}" to Google Play.', AndroidVerifier.SOURCE)]

    def libraries(self, product: BuildProduct, entries: set[str]) -> list[VerificationCheck]:
        resolved = product.prepared.product
        library = AndroidNativeBuild.APP_LIBRARY
        names = [library, *(native.name for native in resolved.primary.native_libraries)]
        missing = [f"lib/{project.target.abi}/lib{name}.so" for project in resolved.projects for name in names if f"lib/{project.target.abi}/lib{name}.so" not in entries]
        if missing:
            listed = ", ".join(f'"{entry}"' for entry in missing)
            return [VerificationCheck.failed("libraries", f"The APK lacks the native libraries {listed}, which the activity and Lua load.", AndroidVerifier.SOURCE)]
        abis = ", ".join(f'"{project.target.abi}"' for project in resolved.projects)
        return [VerificationCheck.passed("libraries", f'The APK holds "lib{library}.so" and the native libraries of the app for {abis}.', AndroidVerifier.SOURCE)]

    def natives(self, product: BuildProduct, apk: AndroidApk, entries: set[str]) -> list[VerificationCheck]:
        """Checks that the library that the activity loads defines, for every ABI, `JNI_OnLoad` and the JNI function of every native method that the classes of the engine in the Android libraries of the SDK declare, since Java looks a native up only when it first calls it, and a missing one crashes the app then."""
        resolved = product.prepared.product
        library = AndroidNativeBuild.APP_LIBRARY
        sdk = resolved.primary.sdk.manifest
        methods = AndroidNativeMethods.of_sdk(sdk.file(AndroidPlatform.MAVEN_FILE), sdk.engine_version)

        checks = []
        for project in resolved.projects:
            entry = f"lib/{project.target.abi}/lib{library}.so"
            if entry not in entries:
                continue
            symbols = ElfFile(apk.read(entry), f'"{entry}" of `{Repository.shown(product.path)}`').defined_symbols()
            missing = [native.shown for native in methods.missing(symbols)]
            if AndroidVerifier.LOAD_ENTRY not in symbols:
                missing.insert(0, AndroidVerifier.LOAD_ENTRY)
            if missing:
                listed = ", ".join(f'"{name}"' for name in missing[: AndroidVerifier.LISTED_NATIVES])
                detail = f'The library "{entry}" lacks the JNI functions of {len(missing)} native methods of the engine, such as {listed}, so the app crashes as soon as Java calls one. Build the app again, and the engine SDK with "haylen sdk build --target android" when the library still lacks them.'
                checks.append(VerificationCheck.failed("natives", detail, AndroidVerifier.SOURCE))
        if not checks:
            abis = ", ".join(f'"{project.target.abi}"' for project in resolved.projects)
            checks.append(VerificationCheck.passed("natives", f'The library "lib{library}.so" defines the JNI functions of every native method of the engine for {abis}.', AndroidVerifier.SOURCE))
        return checks

    @staticmethod
    def system_libraries(product: BuildProduct, apk: AndroidApk, entries: set[str]) -> list[VerificationCheck]:
        """Checks for every ABI that the library of the app needs the system libraries that the engine lists for Android in its SDK, as `AndroidLibraryCheck` describes."""
        resolved = product.prepared.product
        library = f"lib{AndroidNativeBuild.APP_LIBRARY}.so"
        engine_only = resolved.app.kind is AppKind.LUA and not resolved.primary.engine_parts
        problems = []
        for project in resolved.projects:
            entry = f"lib/{project.target.abi}/{library}"
            if entry not in entries:
                continue
            listed = json.loads(project.sdk.file(AndroidPlatform.LIBRARIES_FILE).read_text(encoding="utf-8"))["libraries"]
            elf = ElfFile(apk.read(entry), f'"{entry}" of `{Repository.shown(product.path)}`')
            problems += AndroidLibraryCheck.problems(elf, project.target.abi, listed, engine_only)
        if problems:
            return [VerificationCheck.failed("systemLibraries", problem, AndroidVerifier.SOURCE) for problem in problems]
        return [VerificationCheck.passed("systemLibraries", f'The library "{library}" needs the system libraries that the engine lists for Android.', AndroidVerifier.SOURCE)]

    def manifest(self, product: BuildProduct, apk: AndroidApk) -> list[VerificationCheck]:
        resolved = product.prepared.product
        merged = apk.manifest(self.context)
        removed = AndroidManifestFile.removed_permissions(resolved)
        needs = [("Haylen", "activity", "dev.haylen.HaylenActivity")]
        form_factor = AndroidFormFactor.of(resolved)
        devices = f'The format "{form_factor.package_format}"'
        needs += [(devices, "uses-permission", permission) for permission in form_factor.permissions]
        needs += [(devices, "meta-data", name) for name in form_factor.meta_data]
        for contribution in resolved.primary.of_type(AndroidContributions.PERMISSIONS):
            needs += [(f'The plugin "{contribution.owners[0]}"', "uses-permission", AndroidManifestFile.permission_name(entry)) for entry in contribution.field("permissions")]
        needs += [(devices, "meta-data", AndroidVerifier.LIBRARY_MARKS[library]) for library in form_factor.libraries]
        # The provider loads the plugin classes that the Android parts name, so a plugin without one, such as a module that only adds an intent filter, needs no provider.
        parts = [(plugin, plugin.part(PluginPart.ANDROID)) for plugin in resolved.plugins if plugin.part(PluginPart.ANDROID) is not None]
        classes = sorted(str(part.field("class")) for _, part in parts if part.field("class") is not None)
        if classes:
            listed = ", ".join(f'"{name}"' for name in classes)
            needs.append((f"Starting the plugin classes {listed}", "provider", AndroidPlatform.PLUGIN_PROVIDER))
        for plugin, part in parts:
            module = plugin.folder / str(part.field("module"))
            needs += [(f'The plugin "{plugin.id}"', tag, name) for tag, name in AndroidModuleManifest.needs(module)]

        checks = []
        for owner, tag, name in needs:
            if name in merged.get(tag, set()) or (tag == "activity" and name in merged.get("activity-alias", set())):
                continue
            if tag == "uses-permission" and name in removed:
                detail = f'{owner} needs the permission "{name}", which "platforms.android.manifest.removedPermissions" of "haylen.json" removes, so the calls that need it answer "unsupported". Keep the permission to use them.'
                checks.append(VerificationCheck.warning("manifest", detail, AndroidVerifier.SOURCE))
                continue
            checks.append(VerificationCheck.failed("manifest", f'{owner} needs the {tag} "{name}", which the merged manifest of the built app lacks.', AndroidVerifier.SOURCE))
        if not any(check.outcome is VerificationCheck.Outcome.FAILED for check in checks):
            checks.append(VerificationCheck.passed("manifest", "The merged manifest holds what the engine and every plugin need.", AndroidVerifier.SOURCE))
        return checks

    def devices(self, form_factor: AndroidFormFactor, apk: AndroidApk) -> VerificationCheck:
        """Checks that the merged manifest of a build for watches or cars requires the hardware of those devices, so Google Play offers the bundle to them alone."""
        if form_factor.feature not in apk.required_features(self.context):
            detail = f'The merged manifest of the built app does not require "{form_factor.feature}", so Google Play would offer the bundle of the format "{form_factor.package_format}" to other devices than {form_factor.devices}. Prepare the app again.'
            return VerificationCheck.failed("devices", detail, AndroidVerifier.SOURCE)
        return VerificationCheck.passed("devices", f'The merged manifest requires "{form_factor.feature}", so Google Play offers the app to {form_factor.devices} alone.', AndroidVerifier.SOURCE)

    def companion(self, product: BuildProduct, companion: AndroidCompanion, apk: AndroidApk) -> VerificationCheck:
        """Checks that the Wear OS app of a companion has the application id and the version of the app and the version code of a build for watches, requires a watch and is signed with the key of the app, so the watch takes it as the app of the phone."""
        app = product.prepared.product.app
        path = AndroidCompanion.apk(product.prepared.folders.products, app.identifier)
        if not path.is_file():
            return VerificationCheck.failed("companion", f'The build holds no Wear OS app `{Repository.shown(path)}` of the companion "{companion.name}". Build the app again.', AndroidVerifier.SOURCE)
        watch = AndroidApk(path)
        wanted = (app.identifier, str(AndroidFormFactor.WEAR.version_code(app)), app.version)
        different = [
            f'its {name} is "{built}" instead of "{value}"'
            for name, built, value in zip(("application id", "version code", "version name"), watch.identity(self.context), wanted, strict=True)
            if built != value
        ]
        if AndroidFormFactor.WEAR.feature not in watch.required_features(self.context):
            different.append(f'its manifest does not require "{AndroidFormFactor.WEAR.feature}"')
        signers = watch.certificates(self.context)
        if not signers or signers != apk.certificates(self.context):
            different.append("the key of the app does not sign it")
        if different:
            return VerificationCheck.failed("companion", f'In the Wear OS app of the companion "{companion.name}", {", ".join(different)}. Prepare and build the app again.', AndroidVerifier.SOURCE)
        return VerificationCheck.passed("companion", f'The Wear OS app of the companion "{companion.name}" has the identity, the version and the key of the app.', AndroidVerifier.SOURCE)

    def release(self, product: BuildProduct, apk: AndroidApk, entries: set[str]) -> list[VerificationCheck]:
        """Inspects the protected release that the APK holds, and checks that the APK and the bundle hold every shard of the asset packs of the project."""
        resolved = product.prepared.product
        source = ReleasePackage.of(resolved)
        checks = list(ReleaseTool.of(self.context, product.prepared.product).inspection(source, AndroidPlatform.RELEASE_PROFILE).checks(ReleaseEntry.of_archive(product.path), "assets/app"))
        compressed = apk.compressed(ProtectedRelease.SHARD_SUFFIX)
        if compressed:
            checks.append(VerificationCheck.failed("shards", f'The APK holds the shard "{compressed[0]}" compressed, while the runtime reads shards in place.', AndroidVerifier.SOURCE))

        project = product.prepared.project
        shipped = [
            project / AndroidNativeBuild.PACKAGE,
            *(project / AndroidAssetPacks.FOLDER / name / "src" / "main" / "assets" / "app" for name in AndroidGradleBuild.names(product.prepared, AndroidGradleBuild.INSTALL_PACKS)),
        ]
        shards = sorted(path.name for folder in shipped if folder.is_dir() for path in folder.iterdir() if path.name.endswith(ProtectedRelease.SHARD_SUFFIX))
        lacking = [name for name in shards if f"assets/app/{name}" not in entries]
        if lacking:
            checks.append(VerificationCheck.failed("shards", f'The APK lacks the shard "{lacking[0]}" of its protected release.', AndroidVerifier.SOURCE))
        elif not compressed:
            checks.append(VerificationCheck.passed("shards", f"The APK holds the {len(shards)} shards of its protected release uncompressed.", AndroidVerifier.SOURCE))

        delivered = AndroidGradleBuild.names(product.prepared, AndroidGradleBuild.DELIVERED_PACKS)
        if delivered:
            bundle = AndroidGradleBuild.bundle(product.prepared)
            bundled = AndroidApk(bundle).entries() if bundle.is_file() else set()
            lacking = [f"{pack}/assets/{path.name}" for pack in delivered for path in sorted((project / AndroidAssetPacks.FOLDER / pack / "src" / "main" / "assets").iterdir())]
            lacking = [entry for entry in lacking if entry not in bundled]
            if lacking:
                checks.append(VerificationCheck.failed("bundle", f'The bundle `{Repository.shown(bundle)}` lacks "{lacking[0]}" of the asset packs that Google Play delivers.', AndroidVerifier.SOURCE))
            else:
                checks.append(VerificationCheck.passed("bundle", f"The bundle holds the asset packs {', '.join(f'"{pack}"' for pack in delivered)}.", AndroidVerifier.SOURCE))
        return checks
