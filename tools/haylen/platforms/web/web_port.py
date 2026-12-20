import dataclasses
import shutil

from haylen.cmake.engine_sdk_tree import EngineSdkTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.model.environment_report import EnvironmentReport
from haylen.model.port_description import PortDescription
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.platforms.web.web_platform import WebPlatform
from haylen.sdk.sdk_folder import SdkFolder
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.emscripten import Emscripten


class WebPort(EnginePort):
    """The engine port of the web, which compiles the engine with the pinned Emscripten in one build tree into the web SDK: the web player, which runs any package that the page hands it and draws through WebGPU or WebGL2, whichever starts first among the ones the page asks for, next to the processor of its audio output, the worker of its content store and the page side and the worker of the Worker mode, and the Emscripten CMake package that release runtimes and C++ apps link against."""

    NAME = "web"
    VERSION = Repository.engine_version()
    # The page of the default shell of `haylen_add_app` with its logo, which plays the zipped package that its address names, as `haylen.html?package=app.zip`, and which the sites of apps leave out.
    PLAYER_PAGE = ("haylen.html", "haylen-logo.svg")
    SLICE = "web-wasm32"
    TOOLS = ("cmake", "ninja", "Emscripten", "haylen-shaderc")

    def describe(self) -> PortDescription:
        return PortDescription(name=WebPort.NAME, contract=Contract.ENGINE_PORT, version=WebPort.VERSION, targets=(WebPlatform.ENGINE,), tools=WebPort.TOOLS, host_tools=(), operations=frozenset())

    def check_environment(self, target: str) -> EnvironmentReport:
        """Needs CMake and Ninja on the path. Emscripten installs on the first build, so its absence is no problem here."""
        return EnvironmentReport(tools=(BuildTools.CMAKE.status(self.context.process), BuildTools.NINJA.status(self.context.process)), problems=())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        architectures = request.architectures or (WebPlatform.ARCHITECTURE,)
        if tuple(architectures) != (WebPlatform.ARCHITECTURE,):
            raise UnsupportedTargetError(f'The web builds for "{WebPlatform.ARCHITECTURE}" alone.')

        configuration = request.configuration.value
        tree = EngineSdkTree(self.context, f"web-{configuration.lower()}")
        self.configure(tree, configuration)
        tree.tree.build(["haylen", "haylen-sdk"], configuration)

        folder = SdkFolder(request.folder, WebPort.NAME, WebPort.VERSION, request.revision, request.configuration)
        folder.begin()
        installed = folder.slice_folder(WebPort.SLICE)
        tree.tree.install("haylen-sdk", installed, configuration)
        player = installed / "player"
        player.mkdir()
        for name in (*WebPlatform.PLAYER_FILES, *WebPort.PLAYER_PAGE):
            shutil.copy2(tree.folder / "bin" / "haylen" / name, player / name)

        files = {
            "cmake": EngineSdkTree.package_folder(installed).relative_to(request.folder).as_posix(),
            "player": player.relative_to(request.folder).as_posix(),
            "platform": (installed / "share" / "haylen" / "platform" / "web").relative_to(request.folder).as_posix(),
            SdkSlice.SHADERS: (installed / SdkSlice.SHADERS_FOLDER).relative_to(request.folder).as_posix(),
        }
        # The slice holds the graphics APIs that the engine tree built.
        built = dataclasses.replace(WebPlatform.ENGINE, graphics_apis=tree.graphics_apis())
        added = SdkSlice.of(built, (WebPlatform.ARCHITECTURE,), EngineSdkTree.libraries(installed, request.folder), files)
        return folder.save(added, ())

    def configure(self, tree: EngineSdkTree, configuration: str) -> None:
        """Configures the web tree with the pinned Emscripten when it was never configured, its configure failed, or another Emscripten or the shader compiler of another pin configured it."""
        tree.tree.clear_for(None)
        if tree.is_current() and not Emscripten.is_stale(tree.folder):
            return
        command = tree.command(configuration, "-G", "Ninja", "-DHAYLEN_BUILD_TOOLS=OFF")
        self.context.terminal.step(f"Configuring the engine of the web in `{Repository.shown(tree.folder)}`")
        tree.tree.configure_for_web(command)
