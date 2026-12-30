import json
import os
import re
from collections.abc import Mapping
from functools import partial
from pathlib import Path

from haylen.content.release_entry import ReleaseEntry
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.native.machine_folders import MachineFolders
from haylen.native.symbol_resolution import SymbolResolution
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.app_clip import AppClip
from haylen.platforms.apple.apple_contributions import AppleContributions
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.apple_scenes import AppleScenes
from haylen.platforms.apple.apple_sdk_files import AppleSdkFiles
from haylen.platforms.apple.apple_signing import AppleSigning
from haylen.platforms.apple.dsym_symbols import DsymSymbols
from haylen.platforms.apple.info_plist_keys import InfoPlistKeys
from haylen.platforms.apple.property_lists import PropertyLists
from haylen.platforms.apple.watch_app import WatchApp
from haylen.platforms.apple.xcode_target import XcodeTarget


class AppleVerifier:
    """Examines a built Apple app for what the engine and the plugins of its target need: the architectures of its code, the system frameworks it links, the Objective-C classes of the plugins, the Info.plist keys, the entitlements it is signed with, the privacy declarations, the resources of the plugins, the watch app of a companion and the App Clip of an `appVariant` contribution with its size, and in Release that it ships only the protected release of the app and that its code and its symbols name no folder of this machine."""

    SOURCE = "apple"
    # The settings of the identity of an app that values of plugins name as `$(NAME)`, which Xcode replaces when it builds the Info.plist and the entitlements.
    SETTING = re.compile(r"\$\((\w+)\)")
    # The folder of a dSYM that holds the relocation map of each architecture, which `dsymutil` writes.
    RELOCATIONS = "Relocations"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def expand(value: object, settings: Mapping[str, str]) -> object:
        if isinstance(value, str):
            return AppleVerifier.SETTING.sub(lambda match: settings.get(match[1], match[0]), value)
        if isinstance(value, list):
            return [AppleVerifier.expand(item, settings) for item in value]
        if isinstance(value, dict):
            return {key: AppleVerifier.expand(item, settings) for key, item in value.items()}
        return value

    def verify(self, product: BuildProduct, target: XcodeTarget) -> VerificationReport:
        resolved = product.prepared.product
        project = resolved.primary
        app = resolved.app
        bundle = AppBundle(self.context, product.path, target.runs_on_mac)
        settings = AppleProject.identity(app)
        checks: list[VerificationCheck] = []

        wanted = {project_target.target.architecture for project_target in resolved.projects}
        built = bundle.architectures()
        missing = sorted(wanted - built)
        checks.append(self.check("architectures", not missing, f"The app holds the code of {', '.join(sorted(built))}.", f"The app lacks the code of {', '.join(missing)}, which the product names."))

        sdk_settings = json.loads(project.sdk.file(AppleSdkFiles.SETTINGS).read_text(encoding="utf-8"))
        frameworks = {name: "the engine" for name in sdk_settings["frameworks"][target.frameworks]}
        frameworks |= {str(contribution.fields["name"]): f'the plugin "{contribution.owners[0]}"' for contribution in project.of_type(AppleContributions.FRAMEWORK)}
        linked = bundle.linked()
        absent = [f'"{name}" of {owner}' for name, owner in frameworks.items() if name not in linked]
        checks.append(self.check("frameworks", not absent, "The app links every system framework of the engine and its plugins.", f"The app does not link {', '.join(absent)}."))

        listed = AppleProject.APP_INTENTS not in linked or AppleProject.uses_app_intents(project)
        checks.append(
            self.check(
                "appIntents",
                listed,
                "The system finds the intents of the app.",
                f'The app uses "{AppleProject.APP_INTENTS}", which no plugin names, so the system finds none of its intents. Add {{"type": "apple.framework", "name": "{AppleProject.APP_INTENTS}"}} to the "contributions" of the `plugin.json` of the plugin that brings them.',
            )
        )

        classes = bundle.classes()
        lost = [f'"{name}" of the plugin "{owner}"' for owner, name in AppleProject.plugin_classes(project.plugins).items() if name not in classes]
        checks.append(self.check("classes", not lost, "The app holds the class of every plugin.", f"The app lacks the classes {', '.join(lost)}, so those plugins do not load."))
        scenes = project.of_type(AppleContributions.SCENE)
        lost_delegates = [f'"{scene.fields["delegateClass"]}" of the plugin "{scene.owners[0]}"' for scene in scenes if scene.fields["delegateClass"] not in classes]
        checks.append(
            self.check(
                "scenes", not lost_delegates, "The app holds the delegate of every scene of its plugins.", f"The app lacks the scene delegates {', '.join(lost_delegates)}, so those scenes do not run."
            )
        )

        needed = InfoPlistKeys.of(app, target)
        if target.folder != "macos":
            needed |= PropertyLists.join([("the engine", {AppleScenes.MANIFEST: {}}), *AppleScenes.layers(scenes)], f'the scenes of "{target.name}"')
        for contribution in project.of_type(AppleContributions.INFO_PLIST):
            needed |= Frozen.thaw(contribution.fields["values"])
        checks.append(self.holds("infoPlist", bundle.info, needed, settings, "the Info.plist"))
        signed = bundle.entitlements()
        signing = AppleSigning(self.context, project, target)
        for contribution in project.of_type(AppleContributions.ENTITLEMENTS):
            checks.append(self.holds("entitlements", signed, signing.kept(Frozen.thaw(contribution.fields["values"])), settings, "the entitlements it is signed with"))
        privacy = bundle.privacy()
        checks.append(self.holds("privacy", privacy, PropertyLists.read(project.sdk.file(AppleSdkFiles.PRIVACY)), settings, "the privacy manifest"))
        for contribution in project.of_type(AppleContributions.PRIVACY):
            checks.append(self.holds("privacy", privacy, Frozen.thaw(contribution.fields["values"]), settings, "the privacy manifest"))

        companions = project.of_type(CoreContributions.COMPANION_APP)
        if companions:
            checks.append(self.watch_app(bundle, str(companions[0].fields["name"]), app))
        variants = project.of_type(CoreContributions.APP_VARIANT)
        if variants:
            checks += self.app_clip(bundle, variants[0], resolved)

        absent_resources = [str(contribution.fields["file"]).rsplit("/", 1)[-1] for contribution in project.of_type(AppleContributions.RESOURCE)]
        absent_resources = [name for name in absent_resources if not (bundle.resources / name).exists()]
        checks.append(self.check("resources", not absent_resources, "The app holds the resources of its plugins.", f"The app lacks the resources {', '.join(absent_resources)} of its plugins."))

        if resolved.configuration is Configuration.RELEASE:
            releases = ReleaseTool.of(self.context, resolved)
            folder = bundle.package.relative_to(product.path).as_posix()
            checks += releases.inspection(ReleasePackage.of(resolved), XcodeTarget.RELEASE_PROFILE).checks(ReleaseEntry.of_folder(product.path), folder)
            dsym = product.prepared.folders.symbols / f"{product.path.name}.dSYM"
            symbols = DsymSymbols(self.context)
            checks += [SymbolResolution.verify(symbols.resolve(dsym, bundle.executable.name, architecture), dsym, AppleVerifier.SOURCE) for architecture in sorted(built)]
            checks.append(self.machine_folders(product, bundle))
        return VerificationReport(checks=tuple(checks))

    def watch_app(self, bundle: AppBundle, name: str, app: AppManifest) -> VerificationCheck:
        """Checks that the iPhone app embeds the watch app of its companion with the identity, the version and the build of the app, and that the signature of the watch app holds."""
        path = bundle.path / WatchApp.FOLDER / f"{name}.app"
        if not (path / "Info.plist").is_file():
            return AppleVerifier.check("watchApp", False, "", f"The app does not embed the watch app `{WatchApp.FOLDER}/{name}.app` of its companion.")
        info = PropertyLists.read(path / "Info.plist")
        wanted = {
            "CFBundleIdentifier": WatchApp.bundle_identifier(app),
            "WKCompanionAppBundleIdentifier": app.identifier,
            "CFBundleShortVersionString": app.version,
            "CFBundleVersion": str(app.build),
        }
        different = [f'"{key}" is "{info.get(key)}" instead of "{value}"' for key, value in wanted.items() if info.get(key) != value]
        signature = self.context.process.attempt(["codesign", "--verify", "--strict", path], seconds=AppBundle.TOOL_SECONDS)
        if signature.code != 0:
            different.append("its signature does not hold")
        failure = f"In the watch app `{WatchApp.FOLDER}/{name}.app`, {', '.join(different)}."
        return AppleVerifier.check("watchApp", not different, f"The app embeds the signed watch app `{WatchApp.FOLDER}/{name}.app` with its identity, version and build.", failure)

    def app_clip(self, bundle: AppBundle, contribution: MergedContribution, resolved: ResolvedProduct) -> list[VerificationCheck]:
        """Checks that the app embeds its App Clip with the identity, the version and the build of the app and that its signature holds, and in Release that the App Clip ships its content only inside its protected release and stays within the size that the App Store accepts."""
        app = resolved.app
        path = bundle.path / AppClip.FOLDER / f"{AppClip.TARGET}.app"
        shown = f"{AppClip.FOLDER}/{AppClip.TARGET}.app"
        if not (path / "Info.plist").is_file():
            return [AppleVerifier.check("appClip", False, "", f"The app does not embed its App Clip `{shown}`.")]
        info = PropertyLists.read(path / "Info.plist")
        wanted = {"CFBundleIdentifier": AppClip.bundle_identifier(app.identifier), "CFBundleShortVersionString": app.version, "CFBundleVersion": str(app.build)}
        different = [f'"{key}" is "{info.get(key)}" instead of "{value}"' for key, value in wanted.items() if info.get(key) != value]
        if AppClip.KEY not in info:
            different.append(f'its Info.plist lacks "{AppClip.KEY}"')
        signature = self.context.process.attempt(["codesign", "--verify", "--strict", path], seconds=AppBundle.TOOL_SECONDS)
        if signature.code != 0:
            different.append("its signature does not hold")
        failure = f"In the App Clip `{shown}`, {', '.join(different)}."
        checks = [AppleVerifier.check("appClip", not different, f"The app embeds the signed App Clip `{shown}` with its identity, version and build.", failure)]
        if resolved.configuration is not Configuration.RELEASE:
            return checks

        minimum = str(resolved.primary.minimum_system_version.value)
        source = ReleasePackage.of(resolved).of_variant(AppClip.VARIANT, AppClip(contribution, minimum).content)
        checks += ReleaseTool.of(self.context, resolved).inspection(source, XcodeTarget.RELEASE_PROFILE).checks(ReleaseEntry.of_folder(path), bundle.package.name)
        limit = AppClip.limit(contribution, minimum)
        size = AppClip.size(path)
        within = f"The App Clip `{shown}` holds {size} bytes, within the {limit} bytes that the App Store accepts for it."
        over = f"The App Clip `{shown}` holds {size} bytes, more than the {limit} bytes that the App Store accepts for it. Keep less content in it, or let it run on iOS 17 or newer and open through links alone, which raises the limit to {AppClip.DIGITAL_LIMIT} bytes."
        checks.append(AppleVerifier.check("appClipSize", size <= limit, within, over))
        return checks

    def machine_folders(self, product: BuildProduct, bundle: AppBundle) -> VerificationCheck:
        """Checks that the Mach-O files of the app and the debug information of its dSYMs name no folder of this machine, apart from two outputs of the tools of Apple that no option maps. The field `binary-path` of the relocation map that `dsymutil` writes into a dSYM names the binary that Xcode handed it by its full path in the build folder of the product, so the check reads every other file of the dSYMs. The Swift module of the app, which the dSYM carries for the debugger, keeps the full path of the bridging header and its preprocessed contents, which name the headers of the engine in the derived data, so the check leaves out those two records."""
        symbols = product.prepared.folders.symbols
        debug = [path for path in sorted(symbols.rglob("*")) if path.is_file() and AppleVerifier.RELOCATIONS not in path.relative_to(symbols).parts]
        header = product.prepared.folders.project / AppleProject.BRIDGING_HEADER
        shipped = [MachineFolders.Shipped.of_file(path) for path in bundle.binaries()]
        shipped += [MachineFolders.Shipped(f"`{Repository.shown(path)}`", partial(AppleVerifier.without_bridging_header, path, header)) for path in debug]
        folders = MachineFolders.of(product.prepared, self.context.environment)
        return MachineFolders.verify(shipped, folders, AppleVerifier.SOURCE)

    @staticmethod
    def without_bridging_header(path: Path, header: Path) -> bytes:
        """The bytes of a file of a dSYM without the two records of the bridging header that the Swift compiler writes into the module of the app: its path, and its contents as the preprocessor writes them, which start with the line marker of the header and end with the zero byte that the compiler appends."""
        data = bytearray(path.read_bytes())
        for name in dict.fromkeys(os.fsencode(spelling.as_posix()) for spelling in (header, header.resolve())):
            marker = b'# 1 "' + name + b'"'
            start = data.find(marker)
            while start >= 0:
                end = data.find(b"\0", start)
                end = len(data) if end < 0 else end
                data[start:end] = bytes(end - start)
                start = data.find(marker, end)
            start = data.find(name)
            while start >= 0:
                data[start : start + len(name)] = bytes(len(name))
                start = data.find(name, start + len(name))
        return bytes(data)

    @staticmethod
    def check(name: str, passed: bool, success: str, failure: str) -> VerificationCheck:
        if passed:
            return VerificationCheck.passed(name, success, AppleVerifier.SOURCE)
        return VerificationCheck.failed(name, f"{failure} Prepare and build the app again with the backend of its target.", AppleVerifier.SOURCE)

    def holds(self, name: str, built: Mapping, needed: Mapping, settings: Mapping[str, str], where: str) -> VerificationCheck:
        expanded = AppleVerifier.expand(needed, settings)
        lacking = [key for key, value in expanded.items() if not PropertyLists.holds(built, {key: value})]
        return AppleVerifier.check(name, not lacking, f"The app holds the keys of {where} that it needs.", f"The app lacks {', '.join(f'"{key}"' for key in lacking)} in {where}.")
