import dataclasses
from pathlib import Path
from types import MappingProxyType

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.engine_sdk_tree import EngineSdkTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.model.capability import Capability
from haylen.model.engine_target import EngineTarget
from haylen.model.environment_report import EnvironmentReport
from haylen.model.host_tool import HostTool
from haylen.model.port_description import PortDescription
from haylen.model.sdk_license import SdkLicense
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime
from haylen.sdk.sdk_folder import SdkFolder
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.linux_toolchain import LinuxToolchain
from testport.port_record import PortRecord


class PortEngine(EnginePort):
    """The engine port of the platform `test-port`, which a developer installs into the environment of the tooling from outside it: it builds the engine with the CMake port of the folder of its project, whose runtime plays apps without a window on the machine that builds them through a device of the API `port`, and installs the SDK of the architecture of this machine with the capabilities, the app function and the shader tool that the CMake port declares. It reads the CMake port from the folder of its project, so it installs in editable mode from its checkout."""

    NAME = "test-port"
    VERSION = Repository.engine_version()
    TARGET = "test-port-host"
    PLATFORM = "test-port"
    TOOLCHAIN = "test-port-cc"
    RUNTIME = "host-c++"
    MINIMUM_SYSTEM_VERSION = "1.0"
    GRAPHICS_APIS = ("port",)
    SHADER_LANGUAGES = ("spirv",)
    CAPABILITIES = frozenset({Capability.DYNAMIC_LIBRARIES})
    # The runtime of the test port compiles on the desktops, whose machines play its apps.
    HOSTS = frozenset({"macos", "linux", "windows"})
    TOOLS = ("cmake", "ninja", "haylen-shaderc")
    FOLDER = Path(__file__).resolve().parents[1]

    def describe(self) -> PortDescription:
        return PortDescription(
            name=PortEngine.NAME, contract=Contract.ENGINE_PORT, version=PortEngine.VERSION, targets=(PortEngine.engine_target(),), tools=PortEngine.TOOLS, host_tools=(), operations=frozenset()
        )

    @staticmethod
    def engine_target() -> EngineTarget:
        """The target of the engine of the test port on the architecture of this machine."""
        architecture = Host.architecture()
        abis = MappingProxyType({architecture: f"{PortEngine.PLATFORM}-{architecture}"})
        target = Target(
            name=PortEngine.TARGET,
            system=PortEngine.PLATFORM,
            environment=TargetEnvironment.HOST,
            architectures=abis,
            toolchain=PortEngine.TOOLCHAIN,
            minimum_system_version=PortEngine.MINIMUM_SYSTEM_VERSION,
        )
        return EngineTarget(
            target=target,
            runtime=PortEngine.RUNTIME,
            graphics_apis=PortEngine.GRAPHICS_APIS,
            shader_languages=PortEngine.SHADER_LANGUAGES,
            xr_runtimes=XrRuntime.WINDOW,
            capabilities=PortEngine.CAPABILITIES,
        )

    def check_environment(self, target: str) -> EnvironmentReport:
        problems = []
        if Host.system() not in PortEngine.HOSTS:
            problems.append(f'The engine port "{PortEngine.NAME}" builds on macOS, Windows and Linux, and this machine runs "{Host.system()}".')
        if not (PortEngine.FOLDER / "port.cmake").is_file():
            problems.append(f'The engine port "{PortEngine.NAME}" finds no "port.cmake" in `{Repository.shown(PortEngine.FOLDER)}`. Install the port in editable mode from its checkout.')
        tools = [BuildTools.CMAKE.status(self.context.process)]
        if Host.system() != "windows":
            tools.append(BuildTools.NINJA.status(self.context.process))
        if Host.system() == "linux":
            tools.extend(LinuxToolchain.statuses(self.context.process))
        return EnvironmentReport(tools=tuple(tools), problems=tuple(problems))

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        foreign = [name for name in request.targets if name != PortEngine.TARGET]
        if foreign:
            raise UnsupportedTargetError(f'The engine port "{PortEngine.NAME}" builds only "{PortEngine.TARGET}", not {", ".join(f'"{name}"' for name in foreign)}.')
        architecture = Host.architecture()
        if request.architectures is not None and tuple(request.architectures) != (architecture,):
            raise UnsupportedTargetError(f'The engine port "{PortEngine.NAME}" builds only for the architecture of this machine, "{architecture}".')

        configuration = request.configuration.value
        tree = EngineSdkTree(self.context, f"{PortEngine.NAME}-{configuration.lower()}")
        self.configure(tree, configuration)
        tree.tree.build(["haylen-sdk"], configuration)

        folder = SdkFolder(request.folder, PortEngine.NAME, PortEngine.VERSION, request.revision, request.configuration)
        folder.begin()
        installed = folder.slice_folder(f"{PortEngine.PLATFORM}-{architecture}")
        tree.tree.install("haylen-sdk", installed, configuration)
        record = PortEngine.checked_record(installed)

        tools = []
        for name in record.host_tools:
            path = installed / "bin" / name
            if not path.is_file():
                raise BuildError(f'The SDK installed into `{Repository.shown(installed)}` lacks the host tool "{name}" that its port declares. Build the SDK again.')
            tools.append(HostTool(name=name, system=Host.system(), architecture=architecture, path=path.relative_to(request.folder).as_posix()))
        package = EngineSdkTree.package_folder(installed)
        # The slice holds the graphics APIs that the engine tree built and the capabilities that the CMake port declares.
        built = dataclasses.replace(PortEngine.engine_target(), graphics_apis=tree.graphics_apis(), capabilities=record.capabilities)
        files = {"cmake": package.relative_to(request.folder).as_posix(), SdkSlice.SHADERS: (installed / SdkSlice.SHADERS_FOLDER).relative_to(request.folder).as_posix()}
        added = SdkSlice.of(built, (architecture,), EngineSdkTree.libraries(installed, request.folder), files, SdkLicense.installed(installed, request.folder), SdkSlice.Linkage.STATIC)
        return folder.save(added, tuple(tools))

    def configure(self, tree: EngineSdkTree, configuration: str) -> None:
        """Configures the engine tree when it was never configured, its configure failed, the shader compiler of another pin configured it or it was configured with the CMake port of another folder, and starts it again from nothing when other compilers configured it. A port names its own compilers, and this one takes those of the machine, which are the toolchain of Linux there."""
        compilers = LinuxToolchain.compilers()
        tree.tree.clear_for(compilers)
        if tree.is_current() and tree.tree.cache_value("HAYLEN_PORT_DIR") == PortEngine.FOLDER.as_posix():
            return
        options = [*CMakeTree.generator(), f"-DHAYLEN_PORT_DIR={PortEngine.FOLDER.as_posix()}", "-DHAYLEN_BUILD_TOOLS=OFF", *LinuxToolchain.cmake_options(compilers)]
        self.context.terminal.step(f"Configuring the engine of the test port in `{Repository.shown(tree.folder)}`")
        tree.tree.configure(tree.command(configuration, *options))

    @staticmethod
    def checked_record(installed: Path) -> PortRecord:
        """Reads what the CMake port declared into the SDK and refuses an SDK whose port is not the one that this engine port describes."""
        record = PortRecord.load(installed)
        if record.platform != PortEngine.PLATFORM or record.capabilities != PortEngine.CAPABILITIES or not record.app_function:
            raise BuildError(
                f'The CMake port of `{Repository.shown(PortEngine.FOLDER)}` declares the platform "{record.platform}" with the capabilities {sorted(record.capabilities)} and the app function "{record.app_function}", while its engine port declares "{PortEngine.PLATFORM}" with {sorted(PortEngine.CAPABILITIES)} and needs an app function. Make "port.cmake" and the engine port agree.'
            )
        return record
