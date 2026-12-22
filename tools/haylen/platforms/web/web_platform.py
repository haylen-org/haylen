from types import MappingProxyType

from haylen.model.engine_target import EngineTarget
from haylen.model.graphics_api import GraphicsApi
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime
from haylen.toolchains.emscripten import Emscripten


class WebPlatform:
    """What the web backend and the web engine port both declare, so the registry matches the target of one with the target of the other: the system, the binary interface, the toolchain with the pinned Emscripten, which keeps no ABI between its versions, the graphics APIs and the files of the web player that every site holds."""

    SYSTEM = "web"
    PLATFORM = "web"
    RELEASE_PROFILE = "web"
    ARCHITECTURE = "wasm32"
    ABIS = MappingProxyType({"wasm32": "wasm32-emscripten"})
    TOOLCHAIN = f"emscripten-{Emscripten.VERSION}"
    RUNTIME = "libc++"
    # A page runs in any browser that starts WebGPU or WebGL2, which the loader checks, so the web declares no oldest system.
    MINIMUM = "0"
    GRAPHICS_APIS = GraphicsApi.WEB
    SHADER_LANGUAGES = ("wgsl", "glsl300es")
    TARGET = Target(name="web", system=SYSTEM, environment=TargetEnvironment.DEVICE, architectures=ABIS, toolchain=TOOLCHAIN, minimum_system_version=MINIMUM)
    XR_RUNTIMES = (*XrRuntime.WINDOW, XrRuntime.WEB_XR)
    ENGINE = EngineTarget(target=TARGET, runtime=RUNTIME, graphics_apis=GRAPHICS_APIS, shader_languages=SHADER_LANGUAGES, xr_runtimes=XR_RUNTIMES, capabilities=frozenset())
    # The runtime of a page loads the processor of its audio output and the worker of its content store from next to its script, a page of the Worker mode loads the page side of the runtime and the worker that runs it from there too, and every page shows the splash of the engine.
    PLAYER_FILES = ("haylen.js", "haylen.wasm", "haylen-audio-worklet.js", "haylen-content-store.js", "haylen-page.js", "haylen-worker.js", "haylen-splash.css", "haylen-splash.js")
