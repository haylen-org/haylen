import platform
from collections.abc import Mapping
from dataclasses import dataclass
from types import MappingProxyType

from haylen.core.host import Host
from haylen.model.capability import Capability
from haylen.model.engine_target import EngineTarget
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime
from haylen.toolchains.apple_sdk import AppleSdk


@dataclass(frozen=True)
class DesktopSystem:
    """A desktop system that the desktop port compiles the engine for, on a machine of that system, and that the desktop and player backends build apps for, whose targets it gives them: its architectures with their binary interfaces, the toolchain and the C++ runtime of its builds, its graphics APIs in the order the engine prefers them, the shader languages of their devices and the oldest version of the system that the engine runs on."""

    # A desktop lets every app load native libraries, map executable memory and start processes, which the engine uses there.
    CAPABILITIES = frozenset(Capability)
    # Windows applies the UTF-8 code page of the application manifest, through which the engine reads its command line, from Windows 10 version 1903 on.
    WINDOWS_MINIMUM = "10.0.18362"
    # A Linux app runs on the glibc of the machine that built it or a newer one, which only a Linux machine tells, so another machine declares no floor.
    NO_FLOOR = "0"

    name: str
    architectures: Mapping[str, str]
    toolchain: str
    runtime: str
    graphics_apis: tuple[str, ...]
    shader_languages: tuple[str, ...]
    xr_runtimes: tuple[str, ...]

    @staticmethod
    def all() -> tuple[DesktopSystem, ...]:
        return (
            DesktopSystem(
                "macos",
                MappingProxyType({"arm64": "arm64-apple-macos", "x86_64": "x86_64-apple-macos"}),
                "clang",
                "libc++",
                ("metal",),
                ("msl-macos", "msl-ios", "msl-ios-simulator"),
                XrRuntime.WINDOW,
            ),
            DesktopSystem(
                "windows",
                MappingProxyType({"x86_64": "x86_64-pc-windows-msvc", "arm64": "aarch64-pc-windows-msvc"}),
                "msvc",
                "ucrt",
                ("direct3D12", "direct3D11", "vulkan", "openGl"),
                ("dxil", "hlsl5", "spirv", "glsl430"),
                (*XrRuntime.WINDOW, XrRuntime.OPEN_XR),
            ),
            DesktopSystem(
                "linux",
                MappingProxyType({"x86_64": "x86_64-linux-gnu", "arm64": "aarch64-linux-gnu"}),
                "clang",
                "libstdc++",
                ("vulkan", "openGl"),
                ("spirv", "glsl430"),
                (*XrRuntime.WINDOW, XrRuntime.OPEN_XR),
            ),
        )

    @staticmethod
    def names() -> frozenset[str]:
        return frozenset(system.name for system in DesktopSystem.all())

    @staticmethod
    def of(name: str) -> DesktopSystem:
        return next(system for system in DesktopSystem.all() if system.name == name)

    @staticmethod
    def host() -> DesktopSystem:
        """The desktop system of this machine. A machine of another system takes the Linux row, whose targets it cannot build, which its checks of the environment say."""
        return DesktopSystem.of(Host.system()) if Host.system() in DesktopSystem.names() else DesktopSystem.of("linux")

    @property
    def is_host(self) -> bool:
        return self.name == Host.system()

    @property
    def default_architectures(self) -> tuple[str, ...]:
        """The architecture of this machine on its own system, since the desktop port builds only for the machine it runs on, or the first one elsewhere."""
        if self.is_host and Host.architecture() in self.architectures:
            return (Host.architecture(),)
        return (next(iter(self.architectures)),)

    @property
    def minimum_system_version(self) -> str:
        if self.name == "macos":
            return AppleSdk.MINIMUM_VERSIONS["macOS"]
        if self.name == "windows":
            return DesktopSystem.WINDOWS_MINIMUM
        library, version = platform.libc_ver()
        return version if self.is_host and library == "glibc" and version else DesktopSystem.NO_FLOOR

    def target(self, name: str) -> Target:
        """The target of this system under the name that a backend or the engine port gives it."""
        return Target(name=name, system=self.name, environment=TargetEnvironment.HOST, architectures=self.architectures, toolchain=self.toolchain, minimum_system_version=self.minimum_system_version)

    def engine_target(self) -> EngineTarget:
        """The target that the desktop port compiles the engine of this system for, named `desktop-<system>`."""
        return EngineTarget(
            target=self.target(f"desktop-{self.name}"),
            runtime=self.runtime,
            graphics_apis=self.graphics_apis,
            shader_languages=self.shader_languages,
            xr_runtimes=self.xr_runtimes,
            capabilities=DesktopSystem.CAPABILITIES,
        )
