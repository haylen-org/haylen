import dataclasses
import functools
from collections.abc import Callable, Mapping
from types import MappingProxyType

from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.device import Device
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.package_request import PackageRequest
from haylen.model.platform_description import PlatformDescription
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.preparation_state import PreparationState
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.start_check_request import StartCheckRequest
from haylen.model.target import Target
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_report import VerificationReport
from haylen.native.prefix_maps import PrefixMaps
from haylen.native.symbol_files import SymbolFiles
from haylen.pipeline.preparation import Preparation
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.apple_app_check import AppleAppCheck
from haylen.platforms.apple.apple_build_settings import AppleBuildSettings
from haylen.platforms.apple.apple_contributions import AppleContributions
from haylen.platforms.apple.apple_launcher import AppleLauncher
from haylen.platforms.apple.apple_packages import ApplePackages
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_prebuild import ApplePrebuild
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.apple_signing import AppleSigning
from haylen.platforms.apple.apple_ui_tests import AppleUiTests
from haylen.platforms.apple.apple_verifier import AppleVerifier
from haylen.platforms.apple.background_asset_packs import BackgroundAssetPacks
from haylen.platforms.apple.immersive_spaces import ImmersiveSpaces
from haylen.platforms.apple.ios_devices import IosDevices
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.apple_devices import AppleDevices
from haylen.toolchains.xcode_tools import XcodeTools


class AppleBackend(PlatformBackend):
    """The backend of macOS, Mac Catalyst, iOS and iPadOS, tvOS and visionOS on their devices and simulators. Lua and C++ apps go through one generated XcodeGen project with one app target, which compiles the Swift, Objective-C, C and C++ sources of its plugins and of a C++ app, links `Haylen.xcframework` of the Apple SDK, and the Lua layer of `HaylenLua.xcframework` for an app that runs Lua, and resolves the Swift packages of the plugins with Xcode. It builds with xcodebuild into the build folder of the product, verifies the built app, runs it on this Mac, a simulator or a device and packages it for the people and the stores that take it. The target `macos` is the default target of C++ apps on macOS."""

    NAME = "apple"
    VERSION = Repository.engine_version()
    TOOLS = ("xcodebuild", "xcodegen", "cmake")
    SCHEME = AppleProject.TARGET

    def describe(self) -> PlatformDescription:
        host = Host.architecture()
        operations = frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.PREBUILD, Operation.RUN, Operation.PACKAGE, Operation.DEVICES, Operation.TEST, Operation.CHECK})
        targets = tuple(target.describe(host) for target in ApplePlatform.ALL)
        return PlatformDescription(
            name=AppleBackend.NAME,
            contract=Contract.BACKEND,
            version=AppleBackend.VERSION,
            targets=targets,
            operations=operations,
            tools=AppleBackend.TOOLS,
            contribution_types=AppleContributions.types(),
            plugin_parts=AppleContributions.parts(),
            override_sections=AppleContributions.sections(),
            development_environment=AppleContributions.PLATFORMS,
            device_groups=AppleDevices.GROUPS,
        )

    def check_environment(self, target: Target) -> EnvironmentReport:
        if Host.system() != "macos":
            return EnvironmentReport(tools=(), problems=(f'Xcode builds the apps of Apple platforms only on macOS, and this machine runs "{Host.system()}".',))
        apple = ApplePlatform.named(target.name)
        return EnvironmentReport(
            tools=(
                XcodeTools.xcode(self.context.process),
                XcodeTools.sdk(self.context.process, apple.sdk, apple.xcode_platform),
                XcodeTools.metal(self.context.process, apple.sdk),
                *XcodeTools.host_tools(self.context.process),
            ),
            problems=(),
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        IosDevices.check(app, ApplePlatform.named(target))
        ImmersiveSpaces.check(app, ApplePlatform.named(target))

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        """Generates the project, with the protected release and its bootstrap in Release, which the content tool builds every time, since the keys of the app and the release it follows are no inputs of the preparation. An app for a device names its identifier, which Apple registers for the team that signs it."""
        target = ApplePlatform.named(product.target_name)
        if target.device:
            product.app.require_identifier(f'Signing an app for a device of "{target.name}" needs an identifier that Apple registers for your team')
        ToolchainRequirements.check(product.primary, AppleContributions.toolchain(self.context))
        project = AppleProject(self.context, product, target, folders)
        preparation = Preparation(self.context, product, folders, AppleBackend.NAME, AppleBackend.VERSION, AppleProject.TEMPLATE)
        # The team may come from the environment, which is no input of the product, and it decides how the project signs.
        team = {"team": project.signing.known_team() or ""}
        preparation.state = dataclasses.replace(preparation.state, extra=MappingProxyType(team))
        current = product.configuration is Configuration.DEBUG and preparation.is_current() and PreparationState.read(folders).extra == team
        if current and (project.xcode_project / "project.pbxproj").is_file():
            return preparation.unchanged(project.xcode_project)
        prepared = preparation.finish(project.generate(), project.xcode_project)
        project.generate_xcode_project()
        return prepared

    def build(self, prepared: PreparedProject) -> BuildProduct:
        product = prepared.product
        target = ApplePlatform.named(product.target_name)
        configuration = product.configuration.value
        derived = prepared.folders.build / "derived"
        command: list[object] = [
            "xcodebuild",
            "-project",
            prepared.project,
            "-scheme",
            AppleBackend.SCHEME,
            "-configuration",
            configuration,
            "-destination",
            target.destination,
            "-derivedDataPath",
            derived,
            "-jobs",
            self.context.jobs,
            *AppleBuildSettings.machine(PrefixMaps.of(product, prepared.folders), prepared.folders.build, product.configuration),
            "build",
        ]
        signing = AppleSigning(self.context, product.primary, target)
        signing.report()
        if target.device or signing.signs_mac_with_team():
            signing.provisioning().run(command, signing.team(), signing.without_team())
        else:
            self.context.process.run(command)

        products = derived / "Build" / "Products" / f"{configuration}{target.products}"
        path = products / f"{AppleProject.product_name(product.app)}.app"
        if not path.is_dir():
            raise BuildError(f'Xcode built no app `{Repository.shown(path)}` for "{target.name}", although it succeeded. Prepare the app again with "haylen app prepare".')
        executable = AppBundle(self.context, path, target.runs_on_mac).executable
        components = tuple(ProductComponent(target=project.target, path=executable, kind="code") for project in product.projects)

        auxiliary = []
        if product.configuration is Configuration.RELEASE:
            # Xcode writes a dSYM for the app and for each of its app extensions, which hold the line tables of the engine that the app links.
            app_dsym = products / f"{path.name}.dSYM"
            dsyms = {found.name: found for found in sorted(products.glob("*.dSYM"))} | {app_dsym.name: app_dsym}
            auxiliary.append(SymbolFiles.place(prepared.folders.symbols, dsyms))
            release = ReleaseTool.last(product.app, XcodeTarget.RELEASE_PROFILE)
            auxiliary += BackgroundAssetPacks(self.context).package(product.primary, target, release, prepared.folders.products / "asset-packs")
        return BuildProduct(prepared=prepared, path=path, kind="app", components=components, auxiliary=tuple(auxiliary))

    def verify(self, product: BuildProduct) -> VerificationReport:
        return AppleVerifier(self.context).verify(product, ApplePlatform.named(product.prepared.product.target_name))

    def devices(self) -> tuple[Device, ...]:
        return AppleDevices(self.context).all()

    def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        return ApplePrebuild(self.context).build(request)

    def run_architectures(self, target: str, device: str | None) -> tuple[str, ...] | None:
        """A run on this Mac takes no device, and the default architectures of every other target hold what its devices run."""
        if device is not None and ApplePlatform.named(target).runs_on_mac:
            raise UnsupportedTargetError(
                f'The target "{target}" runs on this Mac, so "app run" takes no "--device" for it. Name the target of the device, such as "ios-simulator" or "ios", or leave out "--device".'
            )
        return None

    def package_architectures(self, target: str) -> tuple[str, ...] | None:
        """A Mac app ships for both processors of the Mac, whichever one builds it."""
        apple = ApplePlatform.named(target)
        return tuple(apple.target.architectures) if apple.runs_on_mac else None

    def check_package(self, product: ResolvedProduct, request: PackageRequest) -> None:
        ApplePackages(self.context, product).check(request)

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        return ApplePackages(self.context, product.prepared.product).package(product, request)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        AppleLauncher(self.context).run(product, launch, ApplePlatform.named(product.prepared.product.target_name))

    def test(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return AppleUiTests(self.context).run(request, build)

    def check(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return AppleAppCheck(self.context, functools.partial(AppleAppCheck.Run, self.context.process)).run(request, build)
