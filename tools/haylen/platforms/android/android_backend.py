import dataclasses
import hashlib
import shutil
from collections.abc import Callable, Mapping
from types import MappingProxyType

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.app_target import AppTarget
from haylen.model.build_product import BuildProduct
from haylen.model.capability import Capability
from haylen.model.configuration import Configuration
from haylen.model.device import Device
from haylen.model.device_group import DeviceGroup
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.package_request import PackageRequest
from haylen.model.platform_description import PlatformDescription
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.signing_request import SigningRequest
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.target import Target
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.preparation import Preparation
from haylen.platforms.android.android_app_check import AndroidAppCheck
from haylen.platforms.android.android_bundle_install import AndroidBundleInstall
from haylen.platforms.android.android_companion import AndroidCompanion
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_form_factor import AndroidFormFactor
from haylen.platforms.android.android_gradle_build import AndroidGradleBuild
from haylen.platforms.android.android_icon import AndroidIcon
from haylen.platforms.android.android_launcher import AndroidLauncher
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.platforms.android.android_prebuild import AndroidPrebuild
from haylen.platforms.android.android_project import AndroidProject
from haylen.platforms.android.android_signing_key import AndroidSigningKey
from haylen.platforms.android.android_template import AndroidTemplate
from haylen.platforms.android.android_ui_tests import AndroidUiTests
from haylen.platforms.android.android_verifier import AndroidVerifier
from haylen.platforms.android.bundletool import Bundletool
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.android_debug_bridge import AndroidDebugBridge
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.android_sdk import AndroidSdk
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.gradle import Gradle
from haylen.toolchains.java import Java


class AndroidBackend(PlatformBackend):
    """The backend of Android, whose target `android` builds one APK for phones, tablets and Android TV with every ABI it is asked for, one resolved project per ABI, or for the watches of Wear OS or the cars of Android Automotive OS with the build profile that ships their format. It generates the whole Gradle project of the app from its template, which Gradle builds with the Android libraries of the engine SDK, and the external native build of Gradle compiles the native code of the app for each ABI against the engine SDK of that ABI. It lists devices and emulators, runs apps on them, packages bundles and creates the keys that sign apps."""

    NAME = "android"
    VERSION = Repository.engine_version()
    APKS = "apks"

    def describe(self) -> PlatformDescription:
        target = AppTarget(
            target=AndroidPlatform.TARGET,
            platform=AndroidPlatform.PLATFORM,
            default_architectures=AndroidNdk.ABIS,
            kinds=frozenset({AppKind.LUA, AppKind.CPP}),
            hosts=frozenset({"macos", "linux", "windows"}),
            host_default=frozenset(),
            requires=frozenset({Capability.DYNAMIC_LIBRARIES}),
            release_profile=AndroidPlatform.RELEASE_PROFILE,
            description="Phones, tablets and Android TV, in one APK with every ABI it is built for, and watches and cars in builds of their own.",
        )
        operations = frozenset(
            {Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.PREBUILD, Operation.RUN, Operation.DEVICES, Operation.PACKAGE, Operation.SIGN, Operation.TEST, Operation.CHECK}
        )
        return PlatformDescription(
            name=AndroidBackend.NAME,
            contract=Contract.BACKEND,
            version=AndroidBackend.VERSION,
            targets=(target,),
            operations=operations,
            tools=("Android SDK", "Android NDK", "Android platform", "JDK", "Gradle", "bundletool", "cmake", "ninja", "adb"),
            contribution_types=MappingProxyType(AndroidContributions.types()),
            plugin_parts=AndroidContributions.parts(),
            override_sections=MappingProxyType({AndroidContributions.SECTION: AndroidContributions.section()}),
            development_environment=AndroidContributions.PLATFORMS,
            device_groups=(DeviceGroup(title=AndroidLauncher.SYSTEM, systems=(AndroidLauncher.SYSTEM, AndroidLauncher.ANDROID_AUTO)),),
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        """Every app suits the targets of this backend, whatever `haylen.json` chooses."""

    def check_environment(self, target: Target) -> EnvironmentReport:
        sdk = AndroidSdk(self.context.environment)
        tools = (
            sdk.status()[0],
            AndroidNdk(sdk).status(),
            sdk.platform_status(AndroidContributions.COMPILE_SDK, AndroidContributions.COMPILE_SDK_MINOR),
            Java(self.context.environment).status(),
            Gradle.status(),
            Bundletool.status(),
            BuildTools.CMAKE.status(self.context.process),
            BuildTools.NINJA.status(self.context.process),
        )
        return EnvironmentReport(tools=tools, problems=())

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        ToolchainRequirements.check(product.primary, AndroidContributions.toolchain(self.context))
        preparation = Preparation(self.context, product, folders, AndroidBackend.NAME, AndroidBackend.VERSION, AndroidTemplate.FOLDER)
        sdk = AndroidSdk(self.context.environment).folder
        cmake = BuildTools.CMAKE.require().parent.parent
        # The Android SDK and the CMake of this machine reach the project too, so another one prepares it again.
        inputs = hashlib.sha256(f"{preparation.state.inputs}\0{sdk.as_posix()}\0{cmake.as_posix()}".encode()).hexdigest()
        preparation.state = dataclasses.replace(preparation.state, inputs=inputs)

        release = None
        if product.configuration is Configuration.RELEASE:
            release = AndroidProject.release(self.context, product)
        elif preparation.is_current():
            return preparation.unchanged(folders.project)

        self.context.terminal.step(f"Generating the Android project `{Repository.shown(folders.project)}`")
        tree = GeneratedTree(folders.project)
        packs = AndroidProject(product, folders, sdk, cmake, AndroidIcon.files(self.context, product)).write(tree, release)
        extra = {AndroidGradleBuild.INSTALL_PACKS: ",".join(packs.install_time), AndroidGradleBuild.DELIVERED_PACKS: ",".join(packs.delivered)}
        preparation.state = dataclasses.replace(preparation.state, extra=MappingProxyType(extra))
        return preparation.finish(tree, folders.project)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        return AndroidGradleBuild(self.context).run(prepared)

    def verify(self, product: BuildProduct) -> VerificationReport:
        return AndroidVerifier(self.context).verify(product)

    def devices(self) -> tuple[Device, ...]:
        return AndroidLauncher(self.context).devices()

    def run_architectures(self, target: str, device: str | None) -> tuple[str, ...] | None:
        return AndroidLauncher(self.context).architectures(device)

    def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        return AndroidPrebuild(self.context).build(request)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        AndroidLauncher(self.context).run(product, launch)

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        """Packages a built app: the formats `bundle`, `wear` and `automotive` copy the bundle of Google Play with its asset packs into the output folder, which the build makes when it has packs that Play delivers and which it builds now otherwise, each for the devices of its build, with the bundle of the Wear OS app of a companion next to the bundle of phones, and the format `apks` builds the APK set of a connected device from the bundle in the local testing mode of Play and installs it, with the option `device` naming the device."""
        form_factor = AndroidFormFactor.of(product.prepared.product)
        bundles = [factor.package_format for factor in AndroidFormFactor]
        if request.format not in (*bundles, AndroidBackend.APKS):
            listed = ", ".join(f'"{name}"' for name in bundles)
            raise InvalidOptionError(f'Android packages apps in the formats {listed} and "{AndroidBackend.APKS}", not in "{request.format}".')
        if request.format in bundles and request.format != form_factor.package_format:
            asked = next(factor for factor in AndroidFormFactor if factor.package_format == request.format)
            raise InvalidOptionError(
                f'The format "{request.format}" packages a build for {asked.devices}, while this build runs on {form_factor.devices} and packages in the format "{form_factor.package_format}". Build the app with a profile whose "formats" name "{request.format}", or package it as "{form_factor.package_format}".'
            )
        unknown = sorted(set(request.options) - ({"device"} if request.format == AndroidBackend.APKS else set()))
        if unknown:
            raise InvalidOptionError(f'The format "{request.format}" of Android takes no option "{unknown[0]}".')

        bundle = AndroidGradleBuild.bundle(product.prepared)
        if not AndroidGradleBuild.names(product.prepared, AndroidGradleBuild.DELIVERED_PACKS):
            bundle = AndroidGradleBuild(self.context).bundle_only(product.prepared)
        if product.prepared.product.configuration is Configuration.RELEASE:
            failed = [check.detail for check in AndroidVerifier.bundle_symbols(product, bundle) if check.outcome is VerificationCheck.Outcome.FAILED]
            if failed:
                raise BuildError(failed[0])
        request.output.mkdir(parents=True, exist_ok=True)
        if request.format in bundles:
            # A bundle for other devices than phones takes the name of its format, so the bundles of every profile lie side by side.
            copied = [request.output / (bundle.name if form_factor is AndroidFormFactor.DEFAULT else f"{bundle.stem}-{request.format}{bundle.suffix}")]
            shutil.copy2(bundle, copied[0])
            # Google Play takes the bundle of the Wear OS app of a companion next to the bundle of the app.
            companion = AndroidCompanion.of(product.prepared.product)
            if companion is not None:
                companion_bundle = AndroidGradleBuild(self.context).companion_bundle(product.prepared, companion)
                copied.append(request.output / companion_bundle.name)
                shutil.copy2(companion_bundle, copied[-1])
            for path in copied:
                self.context.terminal.success(f"Wrote the bundle `{Repository.shown(path)}`.")
            return tuple(str(path) for path in copied)

        device = request.options.get("device")
        serial = AndroidDebugBridge(self.context, AndroidSdk(self.context.environment)).device(str(device) if device is not None else None)
        apks = AndroidBundleInstall(self.context).install(bundle, product.prepared.product.app.folder, serial, request.output / f"{bundle.stem}.apks")
        return (str(apks),)

    def sign(self, request: SigningRequest) -> tuple[str, ...]:
        return AndroidSigningKey.create(self.context, request.app_folder, request.kind, request.options)

    def test(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return AndroidUiTests(self.context).run(request, build)

    def check(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return AndroidAppCheck(self.context).run(request, build)
