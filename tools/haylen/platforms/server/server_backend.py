from types import MappingProxyType

from haylen.cmake.cmake_tree import CMakeTree
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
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
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.override_section import OverrideSection
from haylen.model.package_request import PackageRequest
from haylen.model.platform_description import PlatformDescription
from haylen.model.plugin_part import PluginPart
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.sdk_slice import SdkSlice
from haylen.model.target import Target
from haylen.model.verification_report import VerificationReport
from haylen.native.desktop_system import DesktopSystem
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.prefix_maps import PrefixMaps
from haylen.native.symbol_files import SymbolFiles
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.preparation import Preparation
from haylen.pipeline.product_files import ProductFiles
from haylen.platforms.server.server_container import ServerContainer
from haylen.platforms.server.server_launcher import ServerLauncher
from haylen.platforms.server.server_project import ServerProject
from haylen.platforms.server.server_verifier import ServerVerifier
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.linux_build import LinuxBuild
from haylen.toolchains.linux_toolchain import LinuxToolchain


class ServerBackend(PlatformBackend):
    """The backend of the target `server`, which builds a Lua or C++ app as the dedicated server of this machine with CMake against the installed desktop SDK, a program without a window, a GPU or an audio device that plays the app at a fixed tick rate, and runs it in development with hot reload next to the clients. A server ships from Linux, so only Linux builds the Release of a server, whose protected release and bootstrap the binary carries, and its package is the container image that Docker builds."""

    NAME = "server"
    VERSION = Repository.engine_version()
    TARGET = "server"
    SCHEMA = MappingProxyType(
        {
            "type": "object",
            "additionalProperties": False,
            "properties": {
                "executableName": {
                    "type": "string",
                    "pattern": "^[a-z0-9][a-z0-9-]*$",
                    "description": 'The name of the executable of the server and of its container image in lowercase dash-case, the name of the app folder in lowercase dash-case followed by "-server" by default.',
                }
            },
        }
    )

    def describe(self) -> PlatformDescription:
        system = DesktopSystem.host()
        target = AppTarget(
            target=system.target(ServerBackend.TARGET),
            platform=system.name,
            default_architectures=system.default_architectures,
            kinds=frozenset({AppKind.LUA, AppKind.CPP}),
            hosts=frozenset({system.name}),
            host_default=frozenset(),
            requires=frozenset({Capability.DYNAMIC_LIBRARIES}),
            release_profile=system.name,
            description="The dedicated server of this machine, without a window, a GPU or an audio device, with its container image on Linux.",
        )
        section = OverrideSection(
            name=ServerProject.SECTION,
            platforms=DesktopSystem.names(),
            schema=ServerBackend.SCHEMA,
            contribution_keys=MappingProxyType({}),
            description="The settings and the files of the project of the dedicated server of the app.",
        )
        return PlatformDescription(
            name=ServerBackend.NAME,
            contract=Contract.BACKEND,
            version=ServerBackend.VERSION,
            targets=(target,),
            operations=frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.RUN, Operation.PACKAGE}),
            tools=("cmake", "ninja"),
            contribution_types=ServerBackend.types(system.name),
            plugin_parts=MappingProxyType({PluginPart.ENGINE: frozenset({system.name})}),
            override_sections=MappingProxyType({section.name: section}),
            development_environment=frozenset({system.name}),
        )

    @staticmethod
    def types(system: str) -> MappingProxyType[str, ContributionType]:
        """The binaries and files that plugins put into a server of Windows or Linux, without the launcher, since a server starts by itself, and the libraries of Linux that they reach in the system. The binaries of plugins for a Mac are bundles of its apps, and a server of a Mac serves development alone."""
        if system == "macos":
            return MappingProxyType({})
        product = CoreContributions.product_types(frozenset({system}), "the dedicated server holds next to its executable")
        if system == "linux":
            product[CoreContributions.SYSTEM_LIBRARY] = CoreContributions.system_library()
        return MappingProxyType({name: kind for name, kind in product.items() if name != CoreContributions.LAUNCHER})

    def check_app(self, app: AppManifest, target: str) -> None:
        """Every app builds as a server, whatever `haylen.json` chooses."""

    def check_environment(self, target: Target) -> EnvironmentReport:
        problems = []
        if target.system != Host.system():
            problems.append(f'The server of "{target.system}" builds on a "{target.system}" machine alone, and this one runs "{Host.system()}".')
        tools = [BuildTools.CMAKE.status(self.context.process)]
        if Host.system() != "windows":
            tools.append(BuildTools.NINJA.status(self.context.process))
        if target.system == "linux":
            tools.extend(LinuxToolchain.statuses(self.context.process))
        return EnvironmentReport(tools=tuple(tools), problems=tuple(problems))

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        """Generates the project, after the staged package of a Debug build, or the protected release with the bootstrap of a Linux Release build, which the content tool builds every time, since the keys of the app are no input of the preparation, and the native libraries of this machine."""
        platform = product.platform
        release = product.configuration is Configuration.RELEASE
        if release and platform != "linux":
            raise UnsupportedTargetError(
                f"A server ships from Linux, so only a Linux machine builds the Release of `{Repository.shown(product.app.folder)}`. Build the Debug server here, which runs in development."
            )
        preparation = Preparation(self.context, product, folders, ServerBackend.NAME, ServerBackend.VERSION, ServerProject.TEMPLATE)
        native = HostNativeLibraries.folder(folders)
        files = ProductFiles.folder(folders)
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
        if ServerProject.prebuilt_kind(platform) is PrebuiltEnginePart.Kind.SHARED:
            # The DLL of a prebuilt engine part lies beside the executable, as the native libraries do, while the server links its import library.
            for part in project.engine_parts:
                if part.prebuilt is not None:
                    HostNativeLibraries.copy_into(part.path(part.library(PrebuiltEnginePart.Kind.SHARED).file), native)
        ProductFiles.place(product, ServerProject.names(product), native, files, beside=True, runtime=SdkSlice.SERVER)
        tree = GeneratedTree(folders.project)
        ServerProject(product, content, native, files, bootstrap).write(tree)
        return preparation.finish(tree, folders.project)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        """Builds the project with CMake in the build folder of the product, outside the project, and installs the server into the products of the product."""
        folders = prepared.folders
        configuration = prepared.product.configuration.value
        tree = CMakeTree.of_product(self.context, folders)
        linux = LinuxBuild.of(self.context)
        tree.clear_for(linux.compilers, linux.toolchain)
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
                    *linux.options,
                ],
                linux.environment(self.context),
            )
        self.context.process.run(["cmake", "--build", tree.folder, "--config", configuration, "--parallel", str(self.context.jobs)])
        Folders.remove(folders.products)
        self.context.process.run(["cmake", "--install", tree.folder, "--config", configuration, "--prefix", folders.products])

        executable = folders.products / ServerProject.program(prepared.product)
        components = tuple(ProductComponent(target=project.target, path=executable, kind="executable") for project in prepared.product.projects)
        auxiliary = ()
        if prepared.product.configuration is Configuration.RELEASE:
            built = sorted(path for path in (tree.folder / "symbols").glob("*/*") if path.suffix == ".debug")
            auxiliary = (SymbolFiles.place(folders.symbols, {path.name: path for path in built}),)
        return BuildProduct(prepared=prepared, path=folders.products, kind="app", components=components, auxiliary=auxiliary, libraries=executable.parent)

    def verify(self, product: BuildProduct) -> VerificationReport:
        return ServerVerifier(self.context).verify(product)

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        ServerLauncher(self.context).run(product, launch)

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        """Packages the Release build of a Linux server as its container image."""
        if product.prepared.product.configuration is not Configuration.RELEASE:
            raise InvalidOptionError(
                f'The container image ships the Release build of the server, and the build of `{Repository.shown(product.path)}` is a Debug build. Build it with "--config Release" first.'
            )
        if request.format != ServerContainer.FORMAT:
            raise InvalidOptionError(f'The backend "{ServerBackend.NAME}" packages servers as "{ServerContainer.FORMAT}", not as "{request.format}".')
        return ServerContainer(self.context).package(product, request)
