from types import MappingProxyType
from typing import ClassVar

from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.development.development_reach import DevelopmentReach
from haylen.development.running_app import RunningApp
from haylen.extensions.contract import Contract
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.app_target import AppTarget
from haylen.model.build_product import BuildProduct
from haylen.model.capability import Capability
from haylen.model.configuration import Configuration
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.package_layout import PackageLayout
from haylen.model.platform_description import PlatformDescription
from haylen.model.plugin_part import PluginPart
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.target import Target
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.native.desktop_system import DesktopSystem
from haylen.native.host_engine_parts import HostEngineParts
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.prefix_maps import PrefixMaps
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.preparation import Preparation
from haylen.platforms.player.player_prebuild import PlayerPrebuild
from haylen.platforms.player.player_product_files import PlayerProductFiles
from haylen.resolution.language_runtimes import LanguageRuntimes
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.product_licenses import ProductLicenses


class PlayerBackend(PlatformBackend):
    """The backend of the target `player`, which runs a Lua app or the app of a language runtime in the desktop player of the SDK of this machine in development, with hot reload of the app and its plugins, and compiles nothing of the engine or of the app. Its preparation stages the package with every plugin at `plugins/<id>/`, places the native libraries of the app and its plugins for this machine in the folder that the player searches first, and builds the engine parts of the plugins as libraries that the player loads from the list that `--plugins` names, beside the binaries and files that the plugins put into the product. It is the default target of Lua apps on macOS, Windows and Linux, and it ships no release, which the targets of each platform build."""

    NAME = "player"
    VERSION = Repository.engine_version()
    TARGET = "player"
    SOURCE = "player"
    LUA_ENTRY = "source/main.lua"
    # The Metal device of macOS records a frame capture only with this variable set when the process starts.
    METAL_CAPTURE: ClassVar[dict[str, str]] = {"MTL_CAPTURE_ENABLED": "1"}
    DEVICES: ClassVar[dict[str, str]] = {"macos": "This Mac", "windows": "This PC", "linux": "This computer"}

    def describe(self) -> PlatformDescription:
        system = DesktopSystem.host()
        target = AppTarget(
            target=system.target(PlayerBackend.TARGET),
            platform=system.name,
            default_architectures=system.default_architectures,
            kinds=frozenset({AppKind.LUA}),
            hosts=DesktopSystem.names(),
            host_default=frozenset({AppKind.LUA}),
            requires=frozenset({Capability.DYNAMIC_LIBRARIES}),
            release_profile="",
            description="The desktop player of this machine, which runs a Lua app in development with hot reload.",
        )
        operations = frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.PREBUILD, Operation.RUN})
        return PlatformDescription(
            name=PlayerBackend.NAME,
            contract=Contract.BACKEND,
            version=PlayerBackend.VERSION,
            targets=(target,),
            operations=operations,
            tools=("cmake",),
            contribution_types=PlayerProductFiles.types(system.name),
            plugin_parts=MappingProxyType({PluginPart.ENGINE: frozenset({system.name})}),
            override_sections=MappingProxyType({}),
            development_environment=frozenset({system.name}),
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        """Every app suits the targets of this backend, whatever `haylen.json` chooses."""

    def check_environment(self, target: Target) -> EnvironmentReport:
        if Host.system() in DesktopSystem.names():
            return EnvironmentReport(tools=(), problems=())
        return EnvironmentReport(tools=(), problems=(f'The player runs on macOS, Windows and Linux, and this machine runs "{Host.system()}".',))

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        if product.configuration is Configuration.RELEASE:
            raise UnsupportedTargetError(
                f'The player runs apps in development alone, so it has no "Release" configuration. Build the release of `{Repository.shown(product.app.folder)}` for the target of a platform, such as "windows" or "ios".'
            )
        preparation = Preparation(self.context, product, folders, PlayerBackend.NAME, PlayerBackend.VERSION, None)
        project = product.primary
        if preparation.is_current() and folders.package.is_dir() and HostNativeLibraries.folder(folders).is_dir() and HostEngineParts.file(folders).is_file():
            return preparation.unchanged(folders.project)

        product.package.stage(folders.package)
        package = project.sdk.file("cmake")
        maps = PrefixMaps.of(product, folders)
        HostNativeLibraries(self.context).place(project, package, folders.build / "libraries", HostNativeLibraries.folder(folders), maps)
        HostEngineParts(self.context).place(project, package, folders.build / "engine-parts", HostEngineParts.folder(folders), maps)
        PlayerProductFiles.place(project, HostNativeLibraries.folder(folders), HostEngineParts.folder(folders))
        tree = GeneratedTree(folders.project)
        for relative, content in ProductLicenses.files(product).items():
            tree.write_bytes(relative, content)
        return preparation.finish(tree, folders.project)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        """Checks that the SDK holds the player, which every app of this machine shares, and builds nothing."""
        project = prepared.product.primary
        player = project.sdk.file("player")
        if not player.is_file():
            raise IncompatibleSdkError(
                f'The SDK `{Repository.shown(project.sdk.manifest.folder)}` lists the player `{Repository.shown(player)}`, which does not exist. Build it again with "haylen sdk build --target {PlayerBackend.TARGET}".'
            )
        package = prepared.folders.package
        components = tuple(ProductComponent(target=entry.target, path=package, kind="package") for entry in prepared.product.projects)
        auxiliary = (player, HostNativeLibraries.folder(prepared.folders), HostEngineParts.file(prepared.folders))
        return BuildProduct(prepared=prepared, path=package, kind="package", components=components, auxiliary=auxiliary, libraries=HostEngineParts.folder(prepared.folders))

    def verify(self, product: BuildProduct) -> VerificationReport:
        """Checks the staged package: its manifest, its entry point, which is the Lua entry or the entry of the language runtime of its kind as its source or as the code of its compiler, and every plugin at `plugins/<id>/` with its manifest and Lua modules."""
        package = product.path
        resolved = product.prepared.product
        checks = []
        runtime = LanguageRuntimes.of_app(resolved.app, resolved.primary.contributions)
        entries = (PlayerBackend.LUA_ENTRY,) if runtime is None else LanguageRuntimes.entries(runtime)
        if not (package / PackageLayout.MANIFEST).is_file():
            checks.append(VerificationCheck.failed("package", f'The staged package `{Repository.shown(package)}` lacks "{PackageLayout.MANIFEST}". Prepare the app again.', PlayerBackend.SOURCE))
        if not any((package / entry).is_file() for entry in entries):
            checks.append(VerificationCheck.failed("package", f'The staged package `{Repository.shown(package)}` lacks "{entries[-1]}". Prepare the app again.', PlayerBackend.SOURCE))
        for plugin in resolved.plugins:
            if not (package / "plugins" / plugin.id / PackageLayout.PLUGIN_MANIFEST).is_file():
                checks.append(VerificationCheck.failed("plugins", f'The staged package lacks the plugin "{plugin.id}" at "plugins/{plugin.id}". Prepare the app again.', PlayerBackend.SOURCE))
        if not checks:
            checks.append(VerificationCheck.passed("package", f"The staged package holds the app and its {len(resolved.plugins)} plugins.", PlayerBackend.SOURCE))
        return VerificationReport(checks=tuple(checks))

    def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        return PlayerPrebuild(self.context).build(request)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        """Runs the staged package in the player in development, which connects to the development server of the run through the loopback address of this machine, with the folders of the native libraries and of the libraries that plugins put into the product, the list of the engine parts of the plugins and the folder of the notices of the app."""
        project = product.prepared.product.primary
        folders = product.prepared.folders
        player = project.sdk.file("player")
        package = folders.package
        native = HostNativeLibraries.folder(folders)
        options: list[object] = ["--native", native] if any(native.iterdir()) else []
        if ProductContributions.libraries(project):
            options += ["--native", HostEngineParts.folder(folders)]
        options += ["--plugins", HostEngineParts.file(folders), "--licenses", folders.project / ProductLicenses.FOLDER]
        with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, package) as run:
            capture = PlayerBackend.METAL_CAPTURE if run.developing and Host.system() == "macos" else {}
            environment = {**run.environment, **capture}
            run.show(f"{PlayerBackend.DEVICES[Host.system()]}, in the player")
            run.follow([player, *run.arguments, *options, package, *run.launch_arguments], environment=environment)
