import dataclasses
import shutil

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.engine_sdk_tree import EngineSdkTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.model.environment_report import EnvironmentReport
from haylen.model.host_tool import HostTool
from haylen.model.port_description import PortDescription
from haylen.model.sdk_license import SdkLicense
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.native.desktop_system import DesktopSystem
from haylen.sdk.sdk_folder import SdkFolder
from haylen.toolchains.apple_sdk import AppleSdk
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.linux_build import LinuxBuild
from haylen.toolchains.linux_toolchain import LinuxToolchain
from haylen.toolchains.shader_compiler import ShaderCompiler
from haylen.toolchains.xcode_tools import XcodeTools


class DesktopPort(EnginePort):
    """The engine port of the desktops, which compiles the engine of this machine in one build tree into the SDK of its system and architecture: the CMake package that `find_package(haylen)` imports, with the Lua player object that defines the app of Lua apps, the desktop player that runs any package in development, the headless player `haylen-headless` that runs a package without a window in automatic runs, the dedicated server `haylen-server` that plays a package at a fixed tick rate, the content tool `haylen-content` and the model tool `haylen-model`, all host tools of this machine. It builds only for the machine it runs on, so the SDK of Windows builds on Windows and the SDK of Linux on Linux, and its slice serves the targets `windows`, `linux` and `player`, whatever their names, by their system, environment, binary interface and toolchain."""

    NAME = "desktop"
    VERSION = Repository.engine_version()
    PLAYER = "haylen"
    HEADLESS = "haylen-headless"
    SERVER = "haylen-server"
    CONTENT_TOOL = "haylen-content"
    MODEL_TOOL = "haylen-model"
    TOOLS = ("cmake", "ninja", "haylen-shaderc")

    def describe(self) -> PortDescription:
        targets = tuple(system.engine_target() for system in DesktopSystem.all())
        return PortDescription(
            name=DesktopPort.NAME,
            contract=Contract.ENGINE_PORT,
            version=DesktopPort.VERSION,
            targets=targets,
            tools=DesktopPort.TOOLS,
            host_tools=(DesktopPort.PLAYER, DesktopPort.HEADLESS, DesktopPort.SERVER, DesktopPort.CONTENT_TOOL, DesktopPort.MODEL_TOOL),
            operations=frozenset(),
        )

    def check_environment(self, target: str) -> EnvironmentReport:
        engine = self.describe().target(target)
        problems = []
        if engine is not None and engine.target.system != Host.system():
            system = engine.target.system
            problems.append(f'The engine port "{DesktopPort.NAME}" builds the SDK of "{system}" only on a "{system}" machine, and this one runs "{Host.system()}".')
        tools = [BuildTools.CMAKE.status(self.context.process)]
        if engine is not None and engine.target.system == "linux":
            tools.extend(LinuxToolchain.statuses(self.context.process))
        if engine is not None and engine.target.system == Host.system() == "macos":
            tools.extend((XcodeTools.xcode(self.context.process), XcodeTools.metal(self.context.process, AppleSdk.SLICE_SDKS["macos"])))
        # The build of Windows runs through Visual Studio, and the OpenSSL of its network configures itself with Perl and assembles with NASM, which other systems do not need.
        if Host.system() == "windows":
            tools.extend((BuildTools.GIT.status(self.context.process), BuildTools.PERL.status(self.context.process), BuildTools.NASM.status(self.context.process)))
        else:
            tools.append(BuildTools.NINJA.status(self.context.process))
        tools.append(ShaderCompiler.status(self.context))
        return EnvironmentReport(tools=tuple(tools), problems=tuple(problems))

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        system = DesktopSystem.host()
        description = self.describe()
        foreign = [name for name in request.targets if description.target(name) is None or description.target(name).target.system != Host.system()]
        if foreign:
            raise UnsupportedTargetError(
                f'The engine port "{DesktopPort.NAME}" builds only the SDK of this machine, "{Host.system()}", so it cannot build {", ".join(f'"{name}"' for name in foreign)}.'
            )
        architectures = request.architectures or system.default_architectures
        if tuple(architectures) != (Host.architecture(),):
            raise UnsupportedTargetError(
                f'The engine port "{DesktopPort.NAME}" builds only for the architecture of this machine, "{Host.architecture()}". Build the SDK of another architecture on a machine of it.'
            )

        configuration = request.configuration.value
        tree = EngineSdkTree(self.context, f"desktop-{configuration.lower()}")
        self.configure(tree, configuration)
        tree.tree.build([DesktopPort.PLAYER, DesktopPort.HEADLESS, DesktopPort.SERVER, DesktopPort.CONTENT_TOOL, DesktopPort.MODEL_TOOL, "haylen-sdk"], configuration)

        folder = SdkFolder(request.folder, DesktopPort.NAME, DesktopPort.VERSION, request.revision, request.configuration)
        folder.begin()
        name = f"{system.name}-{Host.architecture()}"
        installed = folder.slice_folder(name)
        tree.tree.install("haylen-sdk", installed, configuration)
        programs = {name: installed / "bin" / Host.executable(name) for name in (DesktopPort.PLAYER, DesktopPort.HEADLESS, DesktopPort.SERVER, DesktopPort.CONTENT_TOOL, DesktopPort.MODEL_TOOL)}
        (installed / "bin").mkdir(parents=True, exist_ok=True)
        for name, program in programs.items():
            shutil.copy2(tree.folder / "bin" / Host.executable(name), program)
        player = programs[DesktopPort.PLAYER]
        headless = programs[DesktopPort.HEADLESS]
        server = programs[DesktopPort.SERVER]
        content_tool = programs[DesktopPort.CONTENT_TOOL]
        model_tool = programs[DesktopPort.MODEL_TOOL]

        files = {
            "cmake": EngineSdkTree.package_folder(installed).relative_to(request.folder).as_posix(),
            "player": player.relative_to(request.folder).as_posix(),
            "headless": headless.relative_to(request.folder).as_posix(),
            "server": server.relative_to(request.folder).as_posix(),
            SdkSlice.SHADERS: (installed / SdkSlice.SHADERS_FOLDER).relative_to(request.folder).as_posix(),
        }
        # The slice holds the graphics APIs that the engine tree built, which a machine without the SDK of one leaves out.
        built = dataclasses.replace(system.engine_target(), graphics_apis=tree.graphics_apis())
        added = SdkSlice.of(
            built, (Host.architecture(),), EngineSdkTree.libraries(installed, request.folder, desktop=True), files, SdkLicense.installed(installed, request.folder), SdkSlice.Linkage.STATIC
        )
        tools = (
            HostTool(name=DesktopPort.CONTENT_TOOL, system=system.name, architecture=Host.architecture(), path=content_tool.relative_to(request.folder).as_posix()),
            HostTool(name=DesktopPort.MODEL_TOOL, system=system.name, architecture=Host.architecture(), path=model_tool.relative_to(request.folder).as_posix()),
            HostTool(name=DesktopPort.PLAYER, system=system.name, architecture=Host.architecture(), path=player.relative_to(request.folder).as_posix()),
            HostTool(name=DesktopPort.HEADLESS, system=system.name, architecture=Host.architecture(), path=headless.relative_to(request.folder).as_posix()),
            HostTool(name=DesktopPort.SERVER, system=system.name, architecture=Host.architecture(), path=server.relative_to(request.folder).as_posix()),
        )
        return folder.save(added, tools)

    def configure(self, tree: EngineSdkTree, configuration: str) -> None:
        """Configures the engine tree when it was never configured, its configure failed or the shader compiler of another pin configured it, and starts it again from nothing when other compilers or another toolchain configured it. Linux builds compile with the toolchain of Linux against its sysroot."""
        linux = LinuxBuild.of(self.context)
        tree.tree.clear_for(linux.compilers, linux.toolchain)
        if tree.is_current():
            return
        options: list[object] = [*CMakeTree.generator(), "-DHAYLEN_BUILD_TOOLS=ON", *linux.options]
        if Host.system() == "macos":
            options.append(f"-DCMAKE_OSX_DEPLOYMENT_TARGET={AppleSdk.MINIMUM_VERSIONS['macOS']}")
        self.context.terminal.step(f"Configuring the engine of this machine in `{Repository.shown(tree.folder)}`")
        tree.tree.configure(tree.command(configuration, *options), linux.environment(self.context))
