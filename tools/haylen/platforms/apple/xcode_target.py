from dataclasses import dataclass, replace
from types import MappingProxyType

from haylen.model.app_kind import AppKind
from haylen.model.app_target import AppTarget
from haylen.model.capability import Capability
from haylen.model.engine_target import EngineTarget
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime


@dataclass(frozen=True)
class XcodeTarget:
    """How Xcode builds one Apple target, which the backend and the engine port share: the target with the name that commands take, its system, where it runs, its architectures and its oldest system version, the platform name of plugins, the slice of `Haylen.xcframework` that holds its engine with the SDK of Xcode that builds the slice, the capabilities of the system that the engine uses there, the shader languages of its Metal device, the Xcode platform and the target folder of the template that its app target takes, the lists of system frameworks of the engine that it links, the device family of a target whose devices the app does not choose, which the iPhone and iPad targets leave empty for `IosDevices`, the folder suffix of its products, the destination of xcodebuild and the family of its simulators or devices."""

    TOOLCHAIN = "xcode"
    RUNTIME = "libc++"
    GRAPHICS_APIS = ("metal",)
    VISIONOS = "visionos"
    RELEASE_PROFILE = "apple"

    target: Target
    platform: str
    slice: str
    sdk: str
    capabilities: frozenset[Capability]
    shader_languages: tuple[str, ...]
    xcframework_platform: str
    xcframework_variant: str | None
    xcode_platform: str
    folder: str
    frameworks: str
    device_family: str
    products: str
    destination: str
    family: str | None
    description: str

    @property
    def name(self) -> str:
        return self.target.name

    @property
    def runs_on_mac(self) -> bool:
        """Whether the app runs on this Mac, as a macOS app or a Mac Catalyst app, whose bundle holds its files in `Contents`."""
        return self.target.environment is TargetEnvironment.HOST

    @property
    def simulator(self) -> bool:
        return self.target.environment is TargetEnvironment.SIMULATOR

    @property
    def device(self) -> bool:
        return self.target.environment is TargetEnvironment.DEVICE

    @property
    def launch_screen(self) -> bool:
        """Whether the app shows a launch screen with the splash of `haylen.json`, which iOS, iPadOS, Mac Catalyst and tvOS do."""
        return self.folder in ("ios", "tvos")

    @property
    def metal_library(self) -> str:
        """The kind of device whose Metal libraries the shaders of an app carry, as the shader compiler takes it: the Metal language of the target, the SDK of Xcode and the target of the libraries at the oldest system version of the engine, as the engine compiles its own."""
        suffix = "-simulator" if self.simulator else "-macabi" if self.xcframework_variant == "maccatalyst" else ""
        return f"{self.shader_languages[0]}={self.sdk},air64-apple-{self.xcframework_platform}{self.target.minimum_system_version}{suffix}"

    @property
    def linker_platform(self) -> str:
        """The name of the platform as the linker of Xcode takes it in `-platform_version`, which is the name of the slice for every platform but Mac Catalyst."""
        return "mac-catalyst" if self.xcframework_variant == "maccatalyst" else self.slice

    def default_architectures(self, host: str) -> tuple[str, ...]:
        """The architectures that a request without `--architecture` builds: the one of this Mac for what runs on it or on its simulators, and the one of devices otherwise."""
        architectures = tuple(self.target.architectures)
        if self.device:
            return architectures
        return (host,) if host in architectures else architectures[:1]

    def describe(self, host: str) -> AppTarget:
        return AppTarget(
            target=self.target,
            platform=self.platform,
            default_architectures=self.default_architectures(host),
            kinds=frozenset({AppKind.LUA, AppKind.CPP}),
            hosts=frozenset({"macos"}),
            host_default=frozenset({AppKind.CPP}) if self.name == "macos" else frozenset(),
            requires=frozenset(),
            release_profile=XcodeTarget.RELEASE_PROFILE,
            description=self.description,
            metal_library=self.metal_library,
        )

    def engine_target(self) -> EngineTarget:
        """The target of the engine port that builds the slice of this target, named after the slice, which matches this target by what it describes."""
        target = replace(self.target, name=self.slice)
        # Only visionOS shows apps in immersive spaces, through the compositor of the system.
        xr_runtimes = (*XrRuntime.WINDOW, XrRuntime.COMPOSITOR_SERVICES) if target.system == XcodeTarget.VISIONOS else XrRuntime.WINDOW
        return EngineTarget(
            target=target, runtime=XcodeTarget.RUNTIME, graphics_apis=XcodeTarget.GRAPHICS_APIS, shader_languages=self.shader_languages, xr_runtimes=xr_runtimes, capabilities=self.capabilities
        )

    @staticmethod
    def target_of(name: str, system: str, environment: TargetEnvironment, slice_name: str, architectures: tuple[str, ...], minimum_system_version: str) -> Target:
        """The target of an Apple platform, whose architectures share the binary interface of its slice: the system and environment of the slice with the C++ library of the system."""
        abis = MappingProxyType(dict.fromkeys(architectures, f"apple-{slice_name}"))
        return Target(name=name, system=system, environment=environment, architectures=abis, toolchain=XcodeTarget.TOOLCHAIN, minimum_system_version=minimum_system_version)
