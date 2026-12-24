import shutil
from pathlib import Path
from types import MappingProxyType
from typing import ClassVar

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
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
from haylen.model.configuration import Configuration
from haylen.model.contribution_type import ContributionType
from haylen.model.environment_report import EnvironmentReport
from haylen.model.launch_request import LaunchRequest
from haylen.model.merge_mode import MergeMode
from haylen.model.operation import Operation
from haylen.model.override_section import OverrideSection
from haylen.model.platform_description import PlatformDescription
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.preparation import Preparation
from haylen.resolution.product_licenses import ProductLicenses
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.linux_toolchain import LinuxToolchain
from testport.linked_parts import LinkedParts
from testport.port_app_project import PortAppProject
from testport.port_verifier import PortVerifier


class PortBackend(PlatformBackend):
    """The backend of the target `test-port`, which a developer installs into the environment of the tooling from outside it, like the backend of a platform whose SDK is private. It builds a Lua app against the SDK of whichever engine port builds the engine of the system `test-port`, through a CMake project that calls `haylen_add_app` and links the parts of the plugins of the type `testPort.part`, copies the executable with its content into the products of the app, verifies the executable, its content and its parts, and runs it on this machine, where the test port plays it without a window. It builds the Debug configuration, which ships the package as it is."""

    NAME = "test-port"
    VERSION = Repository.engine_version()
    TARGET = "test-port"
    SYSTEM = "test-port"
    TOOLCHAIN = "test-port-cc"
    MINIMUM_SYSTEM_VERSION = "1.0"
    RELEASE_PROFILE = "test-port"
    # The runtime of the test port compiles on the desktops, whose machines play its apps.
    HOSTS = frozenset({"macos", "linux", "windows"})
    DEVICE = "This machine, on the test port without a window"
    SECTION: ClassVar[dict[str, object]] = {
        "type": "object",
        "additionalProperties": False,
        "properties": {
            "executable": {
                "type": "string",
                "pattern": "^[a-z][a-z0-9]*(-[a-z0-9]+)*$",
                "description": "The name of the executable of the app, the last word of its identifier by default.",
            },
        },
    }
    # The generator of the projects is the code of this package, so a change of it prepares the projects again.
    TEMPLATE = Path(__file__).resolve().parent

    def describe(self) -> PlatformDescription:
        architecture = Host.architecture()
        abis = MappingProxyType({architecture: f"{PortBackend.SYSTEM}-{architecture}"})
        target = AppTarget(
            target=Target(
                name=PortBackend.TARGET,
                system=PortBackend.SYSTEM,
                environment=TargetEnvironment.HOST,
                architectures=abis,
                toolchain=PortBackend.TOOLCHAIN,
                minimum_system_version=PortBackend.MINIMUM_SYSTEM_VERSION,
            ),
            platform=PortBackend.SYSTEM,
            default_architectures=(architecture,),
            kinds=frozenset({AppKind.LUA}),
            hosts=PortBackend.HOSTS,
            host_default=frozenset(),
            requires=frozenset(),
            release_profile=PortBackend.RELEASE_PROFILE,
            description="A Lua app of the test port, built with CMake against the SDK of its engine port and played on this machine without a window.",
        )
        part = ContributionType(
            name=LinkedParts.TYPE,
            platforms=frozenset({PortBackend.SYSTEM}),
            schema=MappingProxyType(LinkedParts.SCHEMA),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The C++ sources of a plugin that the app links, with the C functions that Lua reaches through native.load.",
        )
        section = OverrideSection(
            name=PortAppProject.SECTION,
            platforms=frozenset({PortBackend.SYSTEM}),
            schema=MappingProxyType(PortBackend.SECTION),
            contribution_keys=MappingProxyType({}),
            description="The executable of the app of the test port.",
        )
        operations = frozenset({Operation.PREPARE, Operation.BUILD, Operation.VERIFY, Operation.RUN})
        return PlatformDescription(
            name=PortBackend.NAME,
            contract=Contract.BACKEND,
            version=PortBackend.VERSION,
            targets=(target,),
            operations=operations,
            tools=("cmake", "ninja"),
            contribution_types=MappingProxyType({LinkedParts.TYPE: part}),
            plugin_parts=MappingProxyType({}),
            override_sections=MappingProxyType({PortAppProject.SECTION: section}),
        )

    def check_app(self, app: AppManifest, target: str) -> None:
        """Every app suits the targets of this backend, whatever `haylen.json` chooses."""

    def check_environment(self, target: Target) -> EnvironmentReport:
        problems = []
        if Host.system() not in PortBackend.HOSTS:
            problems.append(f'The apps of the test port build on macOS, Windows and Linux, and this machine runs "{Host.system()}".')
        tools = [BuildTools.CMAKE.status(self.context.process)]
        if Host.system() != "windows":
            tools.append(BuildTools.NINJA.status(self.context.process))
        if Host.system() == "linux":
            tools.extend(LinuxToolchain.statuses(self.context.process))
        return EnvironmentReport(tools=tuple(tools), problems=tuple(problems))

    @staticmethod
    def cmake_folder(folders: ProductFolders) -> Path:
        return folders.build / "cmake"

    def prepare(self, product: ResolvedProduct, folders: ProductFolders) -> PreparedProject:
        """Generates the project after the staged package of the app, after checking that the SDK holds its CMake package."""
        if product.configuration is not Configuration.DEBUG:
            raise UnsupportedTargetError(
                f'The backend "{PortBackend.NAME}" builds the "Debug" configuration alone, which ships the package as it is, and `{Repository.shown(product.app.folder)}` asks for "{product.configuration.value}".'
            )
        PortAppProject.sdk_package(product)
        preparation = Preparation(self.context, product, folders, PortBackend.NAME, PortBackend.VERSION, PortBackend.TEMPLATE)
        if preparation.is_current() and folders.package.is_dir():
            return preparation.unchanged(folders.project)

        content = product.package.stage(folders.package)
        tree = GeneratedTree(folders.project)
        PortAppProject(product, content).write(tree)
        return preparation.finish(tree, folders.project)

    def build(self, prepared: PreparedProject) -> BuildProduct:
        """Builds the project in the configuration of the engine SDK, whose libraries the executable links, and copies the folder of the executable with its content and the notices of the app into the products of the app."""
        folders = prepared.folders
        configuration = prepared.product.request.engine_configuration.value
        tree = CMakeTree(self.context, PortBackend.cmake_folder(folders))
        # The app compiles with the compilers of its SDK, and a tree of other compilers starts again from nothing.
        compilers = LinuxToolchain.compilers()
        tree.clear_for(compilers)
        if not tree.configured:
            options = [*CMakeTree.generator(), f"-DCMAKE_BUILD_TYPE={configuration}", CMakeTree.WITHOUT_MODULE_SCAN, *LinuxToolchain.cmake_options(compilers)]
            tree.configure(["cmake", "-S", prepared.project, "-B", tree.folder, *options])
        self.context.process.run(["cmake", "--build", tree.folder, "--config", configuration, "--parallel", str(self.context.jobs)])

        name = PortAppProject(prepared.product, folders.package).executable
        Folders.remove(folders.products)
        shutil.copytree(tree.folder / "bin" / name, folders.products / name)
        shutil.copytree(folders.project / ProductLicenses.FOLDER, folders.products / name / ProductLicenses.FOLDER)
        executable = PortBackend.executable(prepared.product, folders)
        components = tuple(ProductComponent(target=project.target, path=executable, kind="executable") for project in prepared.product.projects)
        return BuildProduct(prepared=prepared, path=executable.parent, kind="app", components=components, auxiliary=())

    @staticmethod
    def executable(product: ResolvedProduct, folders: ProductFolders) -> Path:
        name = PortAppProject(product, folders.package).executable
        return folders.products / name / Host.executable(name)

    def verify(self, product: BuildProduct) -> VerificationReport:
        executable = PortBackend.executable(product.prepared.product, product.prepared.folders)
        return VerificationReport(checks=PortVerifier.checks(product, executable))

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        """Plays the built app on this machine in development with its log in the terminal, and fails when the app quits with a status other than 0."""
        executable = PortBackend.executable(product.prepared.product, product.prepared.folders)
        with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, executable.parent / PortVerifier.CONTENT) as run:
            run.show(PortBackend.DEVICE)
            run.follow([executable, *run.arguments], cwd=executable.parent)
