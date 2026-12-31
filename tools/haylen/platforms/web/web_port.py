import dataclasses
import shutil
from pathlib import Path

from haylen.cmake.engine_sdk_tree import EngineSdkTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.model.capability import Capability
from haylen.model.environment_report import EnvironmentReport
from haylen.model.operation import Operation
from haylen.model.port_description import PortDescription
from haylen.model.sdk_license import SdkLicense
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.web_exports import WebExports
from haylen.platforms.web.web_platform import WebPlatform
from haylen.sdk.sdk_folder import SdkFolder
from haylen.shaders.page_shaders import PageShaders
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.emscripten import Emscripten
from haylen.toolchains.shader_compiler import ShaderCompiler


class WebPort(EnginePort):
    """The engine port of the web, which compiles the engine with the pinned Emscripten into the web SDK: the web player, which runs any package that the page hands it and draws through WebGPU or WebGL2, whichever starts first among the ones the page asks for, next to the processor of its audio output, the worker of its content store and the page side and the worker of the Worker mode, and the Emscripten CMake package that release runtimes and C++ apps link against. On request, a second tree compiles the engine as position-independent code into the slice of the dynamic runtime, the player of a web editor, which loads the side modules of the prebuilt engine parts of plugins, with the list of the symbols that it exports to them, and which no app build takes."""

    NAME = "web"
    VERSION = Repository.engine_version()
    # The page of the default shell of `haylen_add_app` with its logo, which plays the zipped package that its address names, as `haylen.html?package=app.zip`, and which the sites of apps leave out.
    PLAYER_PAGE = ("haylen.html", "haylen-logo.svg")
    SLICE = "web-wasm32"
    DYNAMIC_SLICE = "web-wasm32-dynamic"
    TOOLS = ("cmake", "ninja", "Emscripten", "haylen-shaderc")

    def describe(self) -> PortDescription:
        return PortDescription(
            name=WebPort.NAME,
            contract=Contract.ENGINE_PORT,
            version=WebPort.VERSION,
            targets=(WebPlatform.ENGINE,),
            tools=WebPort.TOOLS,
            host_tools=(),
            operations=frozenset({Operation.DYNAMIC_RUNTIME}),
        )

    def check_environment(self, target: str) -> EnvironmentReport:
        """Needs CMake, Ninja and git, through which the first build installs Emscripten."""
        process = self.context.process
        tools = (BuildTools.CMAKE.status(process), BuildTools.NINJA.status(process), BuildTools.GIT.status(process), Emscripten.status(), ShaderCompiler.status(self.context))
        return EnvironmentReport(tools=tools, problems=())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        architectures = request.architectures or (WebPlatform.ARCHITECTURE,)
        if tuple(architectures) != (WebPlatform.ARCHITECTURE,):
            raise UnsupportedTargetError(f'The web builds for "{WebPlatform.ARCHITECTURE}" alone.')

        configuration = request.configuration.value
        folder = SdkFolder(request.folder, WebPort.NAME, WebPort.VERSION, request.revision, request.configuration)
        if request.dynamic_runtime:
            return self.build_dynamic_runtime(request, folder, configuration)

        tree = EngineSdkTree(self.context, f"web-{configuration.lower()}")
        self.configure(tree, configuration)
        tree.tree.build(["haylen", "haylen-sdk"], configuration)

        folder.begin()
        installed = folder.slice_folder(WebPort.SLICE)
        tree.tree.install("haylen-sdk", installed, configuration)
        player = WebPort.copy_player(tree, installed, (*WebPlatform.PLAYER_FILES, *WebPort.PLAYER_PAGE))
        files = {**WebPort.slice_files(request, installed), "player": player.relative_to(request.folder).as_posix()}
        # The slice holds the graphics APIs that the engine tree built.
        built = dataclasses.replace(WebPlatform.ENGINE, graphics_apis=tree.graphics_apis())
        added = SdkSlice.of(built, (WebPlatform.ARCHITECTURE,), EngineSdkTree.libraries(installed, request.folder), files, SdkLicense.installed(installed, request.folder), SdkSlice.Linkage.STATIC)
        return folder.save(added, ())

    def build_dynamic_runtime(self, request: SdkRequest, folder: SdkFolder, configuration: str) -> SdkManifest:
        """Builds the slice of the dynamic runtime in a tree of its own, which compiles the engine as position-independent code: the libraries of the tree first, whose symbols name what the runtime exports to side modules, then the player that exports them. The slice holds the player and the list of what the player offers to side modules, where the packaging of plugins checks the imports of their side modules."""
        tree = EngineSdkTree(self.context, f"web-dynamic-{configuration.lower()}")
        self.configure(tree, configuration, "-DHAYLEN_WEB_DYNAMIC_RUNTIME=ON")
        tree.tree.build(["haylen-sdk"], configuration)

        libraries = sorted((tree.folder / "haylen-sdk" / configuration).glob("*.a"))
        symbols = [symbol for library in libraries for symbol in EnginePartSymbols.parse(self.context.process.capture([Emscripten.tool("llvm-nm"), "-P", "-g", library]))]
        needed = WebExports.of(symbols, WebExports.cxx_library(self.context))
        WebExports.write(tree.folder / WebExports.FILE, needed)
        tree.tree.build(["haylen"], configuration)

        folder.begin()
        installed = folder.slice_folder(WebPort.DYNAMIC_SLICE)
        tree.tree.install("haylen-sdk", installed, configuration)
        player = WebPort.copy_player(tree, installed, WebPlatform.PLAYER_FILES)
        exports = installed / "share" / "haylen" / WebExports.FILE
        WebExports.write(exports, WebExports.offered(needed, player / "haylen.wasm"))
        files = {**WebPort.slice_files(request, installed), "player": player.relative_to(request.folder).as_posix(), "exports": exports.relative_to(request.folder).as_posix()}

        built = dataclasses.replace(WebPlatform.ENGINE, graphics_apis=tree.graphics_apis(), capabilities=frozenset({Capability.DYNAMIC_LIBRARIES}))
        added = SdkSlice.of(built, (WebPlatform.ARCHITECTURE,), EngineSdkTree.libraries(installed, request.folder), files, SdkLicense.installed(installed, request.folder), SdkSlice.Linkage.DYNAMIC)
        return folder.save(added, ())

    @staticmethod
    def copy_player(tree: EngineSdkTree, installed: Path, names: tuple[str, ...]) -> Path:
        """Copies the files of the player, with the shader packages of 3D that a page downloads for a project that brings none."""
        player = installed / "player"
        player.mkdir()
        for name in names:
            shutil.copy2(tree.folder / "bin" / "haylen" / name, player / name)
        for api in tree.graphics_apis():
            PageShaders.write(tree.folder / "share" / "haylen" / "shaders" / PageShaders.FOLDER, api, player)
        return player

    @staticmethod
    def slice_files(request: SdkRequest, installed: Path) -> dict[str, str]:
        """The files that both slices install: the CMake package, the scripts of the page and the shader packages of 3D."""
        return {
            "cmake": EngineSdkTree.package_folder(installed).relative_to(request.folder).as_posix(),
            "platform": (installed / "share" / "haylen" / "platform" / "web").relative_to(request.folder).as_posix(),
            SdkSlice.SHADERS: (installed / SdkSlice.SHADERS_FOLDER).relative_to(request.folder).as_posix(),
        }

    def configure(self, tree: EngineSdkTree, configuration: str, *options: str) -> None:
        """Configures a web tree with the pinned Emscripten when it was never configured, its configure failed, or another Emscripten or the shader compiler of another pin configured it."""
        tree.tree.clear_for(None)
        if tree.is_current() and not Emscripten.is_stale(tree.folder):
            return
        command = tree.command(configuration, "-G", "Ninja", "-DHAYLEN_BUILD_TOOLS=OFF", *options)
        self.context.terminal.step(f"Configuring the engine of the web in `{Repository.shown(tree.folder)}`")
        tree.tree.configure_for_web(command)
