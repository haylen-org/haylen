from collections.abc import Callable, Mapping

from haylen.cmake.cmake_tree import CMakeTree
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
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
from haylen.model.package_request import PackageRequest
from haylen.model.platform_description import PlatformDescription
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.target import Target
from haylen.model.ui_test_request import UiTestRequest
from haylen.model.verification_report import VerificationReport
from haylen.native.desktop_system import DesktopSystem
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.prefix_maps import PrefixMaps
from haylen.native.symbol_files import SymbolFiles
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.preparation import Preparation
from haylen.pipeline.product_files import ProductFiles
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_contributions import DesktopContributions
from haylen.platforms.desktop.desktop_icon import DesktopIcon
from haylen.platforms.desktop.desktop_installer import DesktopInstaller
from haylen.platforms.desktop.desktop_launcher import DesktopLauncher
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.desktop_msix import DesktopMsix
from haylen.platforms.desktop.desktop_prebuild import DesktopPrebuild
from haylen.platforms.desktop.desktop_project import DesktopProject
from haylen.platforms.desktop.desktop_steam import DesktopSteam
from haylen.platforms.desktop.desktop_ui_tests import DesktopUiTests
from haylen.platforms.desktop.desktop_verifier import DesktopVerifier
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.linux_toolchain import LinuxToolchain


class DesktopBackend(PlatformBackend):
    """The backend of the targets `windows` and `linux`, which generates the CMake project of a Lua or C++ app from the template of its platform, builds it against the installed desktop SDK of this machine, installs the app into the products of its folder and runs it there. A Release build ships the protected release of the app with its bootstrap. The packages of a built app are the installer of its platform, the Inno Setup installer of Windows or the `.deb` and the AppImage of Linux, and the depots of Steam. It builds only on a machine of its target system and is the default target of C++ apps there."""

    NAME = "desktop"
    VERSION = Repository.engine_version()
    # The symbol files that `haylen_add_app` keeps beside a release: the debug file on Linux and the PDB on Windows.
    SYMBOL_SUFFIXES = (".debug", ".pdb")

    def describe(self) -> PlatformDescription:
        targets = []
        for name in DesktopContributions.PLATFORMS:
            system = DesktopSystem.of(name)
            target = AppTarget(
                target=system.target(system.name),
                platform=system.name,
                default_architectures=system.default_architectures,
                kinds=frozenset({AppKind.LUA, AppKind.CPP}),
                hosts=frozenset({system.name}),
                host_default=frozenset({AppKind.CPP}),
                requires=frozenset({Capability.DYNAMIC_LIBRARIES}),
                release_profile=system.name,
                description=f"A {system.name.capitalize()} app built with CMake against the desktop SDK, with its installer.",
            )
            targets.append(target)
        operations = frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.PREBUILD, Operation.RUN, Operation.PACKAGE, Operation.TEST})
        return PlatformDescription(
            name=DesktopBackend.NAME,
            contract=Contract.BACKEND,
            version=DesktopBackend.VERSION,
            targets=tuple(targets),
            operations=operations,
            tools=("cmake", "ninja"),
            contribution_types=DesktopContributions.types(),
            plugin_parts=DesktopContributions.parts(),
            override_sections=DesktopContributions.sections(),
            development_environment=frozenset(DesktopContributions.PLATFORMS),
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        """Refuses an oldest system version of Linux, where an app runs on every distribution whose C library is as new as the one of the SDK that builds it."""
        if "minimumSystemVersion" in app.platforms.get("linux", {}):
            raise InvalidManifestError(
                f'A Linux app runs on every distribution whose C library is as new as the one of the SDK that builds it, so "platforms.linux.minimumSystemVersion" of `{app.origin}` has nothing to set. Remove it, and build the SDK on the oldest distribution that the app supports.',
                origin=app.origin,
            )

    def check_environment(self, target: Target) -> EnvironmentReport:
        problems = []
        if target.system != Host.system():
            problems.append(f'The apps of "{target.system}" build on a "{target.system}" machine alone, and this one runs "{Host.system()}".')
        tools = [BuildTools.CMAKE.status(self.context.process)]
        if Host.system() != "windows":
            tools.append(BuildTools.NINJA.status(self.context.process))
        if target.system == "linux":
            tools.extend(LinuxToolchain.statuses(self.context.process))
        return EnvironmentReport(tools=tuple(tools), problems=tuple(problems))

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        """Generates the project, after the staged package of a Debug build, or the protected release with the bootstrap of a Release build, which the content tool builds every time, since the keys of the app are no input of the preparation, and the native libraries of this machine."""
        platform = product.platform
        preparation = Preparation(self.context, product, folders, DesktopBackend.NAME, DesktopBackend.VERSION, DesktopProject.template(platform))
        native = HostNativeLibraries.folder(folders)
        files = ProductFiles.folder(folders)
        release = product.configuration is Configuration.RELEASE
        if not release and preparation.is_current() and folders.package.is_dir() and native.is_dir() and files.is_dir():
            return preparation.unchanged(folders.project)

        bootstrap = None
        if release:
            releases = ReleaseTool.of(self.context, product)
            built = releases.build(ReleasePackage.of(product), platform, product.request.previous_release)
            content = built.shipped
            bootstrap = releases.bootstrap_source(product.app, platform)
        else:
            content = product.package.stage(folders.package)

        project = product.primary
        HostNativeLibraries(self.context).place(project, project.sdk.file("cmake"), folders.build / "libraries", native, PrefixMaps.of(product, folders))
        if DesktopProject.prebuilt_kind(platform) is PrebuiltEnginePart.Kind.SHARED:
            # The DLL of a prebuilt engine part lies beside the executable, as the native libraries do, while the app links its import library.
            for part in project.engine_parts:
                if part.prebuilt is not None:
                    HostNativeLibraries.copy_into(part.path(part.library(PrebuiltEnginePart.Kind.SHARED).file), native)
        ProductFiles.place(product, DesktopProject.names(product), native, files, beside=platform == "windows")
        tree = GeneratedTree(folders.project)
        signed = any(self.context.environment.get(name) for name in (DesktopMsix.CERTIFICATE, DesktopMsix.THUMBPRINT))
        for warning in DesktopProject(product, content, native, files, bootstrap, signed, DesktopIcon.files(self.context, product)).write(tree):
            self.context.terminal.warning(warning)
        return preparation.finish(tree, folders.project)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        """Builds the project with CMake in the build folder of the product, outside the project, and installs the app into the products of the product."""
        folders = prepared.folders
        configuration = prepared.product.configuration.value
        tree = CMakeTree.of_product(self.context, folders)
        # A Linux app compiles with Clang and links with lld, as its SDK does, and a tree of other compilers starts again from nothing.
        compilers = LinuxToolchain.compilers()
        tree.clear_for(compilers)
        if not tree.configured:
            tree.configure(
                [
                    "cmake",
                    "-S",
                    prepared.project,
                    "-B",
                    tree.folder,
                    *CMakeTree.generator(),
                    f"-DCMAKE_BUILD_TYPE={configuration}",
                    CMakeTree.WITHOUT_MODULE_SCAN,
                    *LinuxToolchain.cmake_options(compilers),
                ]
            )
        ToolchainRequirements.check(prepared.product.primary, DesktopContributions.toolchain(prepared.product.platform, tree.folder))
        self.context.process.run(["cmake", "--build", tree.folder, "--config", configuration, "--parallel", str(self.context.jobs)])
        Folders.remove(folders.products)
        self.context.process.run(["cmake", "--install", tree.folder, "--config", configuration, "--prefix", folders.products])

        app = DesktopApp.of_product(prepared.product)
        layout = DesktopLayout.of(prepared.product.platform, app, folders.products)
        components = tuple(ProductComponent(target=project.target, path=layout.executable, kind="executable") for project in prepared.product.projects)
        auxiliary = ()
        if prepared.product.configuration is Configuration.RELEASE:
            built = sorted(path for path in (tree.folder / "symbols").glob("*/*") if path.suffix in DesktopBackend.SYMBOL_SUFFIXES)
            auxiliary = (SymbolFiles.place(folders.symbols, {path.name: path for path in built}),)
        return BuildProduct(prepared=prepared, path=folders.products, kind="app", components=components, auxiliary=auxiliary)

    def verify(self, product: BuildProduct) -> VerificationReport:
        return DesktopVerifier(self.context).verify(product)

    def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        return DesktopPrebuild(self.context).build(request)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        """Registers the links of the URL schemes of the app for the installed app and runs it, in development with the Debug configuration."""
        DesktopLauncher(self.context).run(product, launch)

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        """Packages a Release build as the installer of its platform with CPack or as the MSIX package of Windows, or lays it out as the depots of Steam."""
        resolved = product.prepared.product
        if resolved.configuration is not Configuration.RELEASE:
            raise InvalidOptionError(
                f'The packages of an app ship its Release build, and the build of `{Repository.shown(product.path)}` is "{resolved.configuration.value}". Build the app with "--config Release" first.'
            )
        if request.format == DesktopInstaller.FORMAT:
            return DesktopInstaller(self.context).package(product, request)
        if request.format == DesktopSteam.FORMAT:
            return DesktopSteam(self.context).package(product, request)
        if request.format == DesktopMsix.FORMAT:
            return DesktopMsix(self.context).package(product, request)
        raise InvalidOptionError(f'The backend "{DesktopBackend.NAME}" packages apps as "{DesktopInstaller.FORMAT}", "{DesktopMsix.FORMAT}" or "{DesktopSteam.FORMAT}", not as "{request.format}".')

    def test(self, request: UiTestRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        return DesktopUiTests(self.context).run(request, build)
