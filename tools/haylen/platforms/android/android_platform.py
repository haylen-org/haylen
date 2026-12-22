from types import MappingProxyType

from haylen.model.capability import Capability
from haylen.model.engine_target import EngineTarget
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime
from haylen.toolchains.android_ndk import AndroidNdk


class AndroidPlatform:
    """What the Android backend and the Android engine port both declare, so the registry matches the target of one with the target of the other: the system, the binary interfaces, the toolchain and the C++ runtime, the oldest API level, the graphics APIs and the capabilities of the system that the engine uses there."""

    SYSTEM = "android"
    PLATFORM = "android"
    # The architectures of Android are its binary interfaces, which the commands take by their names.
    ABIS = MappingProxyType({abi: abi for abi in AndroidNdk.ABIS})
    TOOLCHAIN = f"ndk-{AndroidNdk.VERSION}"
    RUNTIME = "c++_static"
    MINIMUM_API = AndroidNdk.MINIMUM_API
    GRAPHICS_APIS = ("vulkan", "openGlEs")
    SHADER_LANGUAGES = ("spirv", "glsl300es", "glsl310es")
    CAPABILITIES = frozenset(Capability)
    TARGET = Target(name="android", system=SYSTEM, environment=TargetEnvironment.DEVICE, architectures=ABIS, toolchain=TOOLCHAIN, minimum_system_version=str(MINIMUM_API))
    XR_RUNTIMES = (*XrRuntime.WINDOW, XrRuntime.OPEN_XR)
    ENGINE = EngineTarget(target=TARGET, runtime=RUNTIME, graphics_apis=GRAPHICS_APIS, shader_languages=SHADER_LANGUAGES, xr_runtimes=XR_RUNTIMES, capabilities=CAPABILITIES)
    RELEASE_PROFILE = "android"
    # The libraries that the Gradle project of the Android libraries publishes as `dev.haylen:<module>`.
    LIBRARIES = ("haylen-plugin-api", "haylen", "haylen-links", "haylen-coroutines", "haylen-wear")
    # The provider of the `haylen` library that starts the native parts of the plugins when the process starts, which the manifest of an app with such parts declares.
    PLUGIN_PROVIDER = "dev.haylen.HaylenPluginProvider"
    # The names of the files of an Android SDK in its manifest: the CMake package of each ABI, the list of the system libraries that the engine links on each ABI and the local Maven repository of the Android libraries.
    CMAKE_FILE = "cmake"
    LIBRARIES_FILE = "libraries"
    MAVEN_FILE = "maven"
