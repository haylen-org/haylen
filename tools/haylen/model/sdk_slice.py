from collections.abc import Mapping
from dataclasses import dataclass
from enum import StrEnum
from pathlib import Path

from haylen.core.frozen import Frozen
from haylen.model.capability import Capability
from haylen.model.engine_target import EngineTarget
from haylen.model.sdk_license import SdkLicense
from haylen.model.target_environment import TargetEnvironment


@dataclass(frozen=True)
class SdkSlice:
    """The part of an SDK that serves one system and environment: the architectures it holds with their binary interface, the toolchain and the C++ runtime that compiled it, the oldest system version it runs on, its graphics APIs, the shader languages that their devices read, which are all that the shader packages of its apps carry, its XR runtimes, the capabilities of the system that the engine uses there, its libraries by name and its files by name, such as its headers, its CMake package or the folder of its shader packages of 3D, both relative to the SDK folder, and the licenses of what its libraries carry. The libraries are `haylen` with the engine, `haylen-runtime`, `haylen-lua` with the Lua layer, which only the apps that run Lua link, `haylen-player` with the Lua player and, on the desktops, `haylen-server` with the dedicated server, which server apps link instead of the runtime, and `haylen-test` with the GoogleTest of the test kit, which the tests of plugins link, and a slice that merges libraries, as the Apple slices do, lists the merged ones. Its linkage tells the slices that apps link from the slice of a dynamic runtime, which only a web editor runs and no app build takes."""

    class Linkage(StrEnum):
        """How the engine of a slice reaches what runs it: linked into the apps that build against it, or into a dynamic runtime that loads the engine parts of plugins as side modules."""

        STATIC = "static"
        DYNAMIC = "dynamic"

    # The file of a slice that names the folder holding `haylen-shaders` with the full shader packages of 3D, which the SDK installs next to its players.
    SHADERS = "shaders"
    SHADERS_FOLDER = Path("share") / "haylen" / "shaders"

    ENGINE = "haylen"
    RUNTIME = "haylen-runtime"
    LUA = "haylen-lua"
    PLAYER = "haylen-player"
    SERVER = "haylen-server"
    TEST = "haylen-test"

    system: str
    environment: TargetEnvironment
    architectures: tuple[str, ...]
    abi: str
    toolchain: str
    runtime: str
    minimum_system_version: str
    graphics_apis: tuple[str, ...]
    shader_languages: tuple[str, ...]
    xr_runtimes: tuple[str, ...]
    capabilities: frozenset[Capability]
    libraries: Mapping[str, str]
    files: Mapping[str, str]
    licenses: tuple[SdkLicense, ...]
    linkage: SdkSlice.Linkage

    @staticmethod
    def of(engine: EngineTarget, architectures: tuple[str, ...], libraries: Mapping[str, str], files: Mapping[str, str], licenses: tuple[SdkLicense, ...], linkage: SdkSlice.Linkage) -> SdkSlice:
        """The slice that an engine port builds for some architectures of one of its targets, which share one binary interface."""
        target = engine.target
        (abi,) = {target.architectures[architecture] for architecture in architectures}
        return SdkSlice(
            system=target.system,
            environment=target.environment,
            architectures=architectures,
            abi=abi,
            toolchain=target.toolchain,
            runtime=engine.runtime,
            minimum_system_version=target.minimum_system_version,
            graphics_apis=engine.graphics_apis,
            shader_languages=engine.shader_languages,
            xr_runtimes=engine.xr_runtimes,
            capabilities=engine.capabilities,
            libraries=Frozen.freeze(dict(libraries)),
            files=Frozen.freeze(dict(files)),
            licenses=licenses,
            linkage=linkage,
        )

    @staticmethod
    def parse(entry: Mapping[str, object]) -> SdkSlice:
        return SdkSlice(
            system=str(entry["system"]),
            environment=TargetEnvironment(entry["environment"]),
            architectures=tuple(entry["architectures"]),
            abi=str(entry["abi"]),
            toolchain=str(entry["toolchain"]),
            runtime=str(entry["runtime"]),
            minimum_system_version=str(entry["minimumSystemVersion"]),
            graphics_apis=tuple(entry["graphicsApis"]),
            shader_languages=tuple(entry["shaderLanguages"]),
            xr_runtimes=tuple(entry["xrRuntimes"]),
            capabilities=frozenset(Capability(capability) for capability in entry["capabilities"]),
            libraries=Frozen.freeze(dict(entry["libraries"])),
            files=Frozen.freeze(dict(entry.get("files", {}))),
            licenses=tuple(SdkLicense.parse(item) for item in entry["licenses"]),
            linkage=SdkSlice.Linkage(entry["linkage"]),
        )

    def describe(self) -> dict[str, object]:
        return {
            "system": self.system,
            "environment": self.environment.value,
            "architectures": list(self.architectures),
            "abi": self.abi,
            "toolchain": self.toolchain,
            "runtime": self.runtime,
            "minimumSystemVersion": self.minimum_system_version,
            "graphicsApis": list(self.graphics_apis),
            "shaderLanguages": list(self.shader_languages),
            "xrRuntimes": list(self.xr_runtimes),
            "capabilities": sorted(capability.value for capability in self.capabilities),
            "libraries": dict(self.libraries),
            "files": dict(self.files),
            "licenses": [entry.describe() for entry in self.licenses],
            "linkage": self.linkage.value,
        }
