from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.capability import Capability
from haylen.model.target_environment import TargetEnvironment
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.toolchains.apple_sdk import AppleSdk


class ApplePlatform:
    """What the Apple backend and the engine port both declare, so the registry matches the target of one with the target of the other: the targets, one per slice of `Haylen.xcframework`, each with how Xcode builds it. The visionOS simulator runs arm64 alone, since the OpenSSL that the engine builds for visionOS takes no architecture and comes out arm64."""

    # Mac Catalyst counts its versions like iOS, and its first version whose C++ library formats floating point is 16.4, the one of macOS 13.3, which `engine/cmake/haylen-catalyst.toolchain.cmake` names too.
    CATALYST_MINIMUM = "16.4"
    MAC_CAPABILITIES = frozenset(Capability)
    CATALYST_CAPABILITIES = frozenset({Capability.DYNAMIC_LIBRARIES, Capability.PROCESSES})
    MOBILE_CAPABILITIES = frozenset({Capability.DYNAMIC_LIBRARIES})

    ALL = (
        XcodeTarget(
            target=XcodeTarget.target_of("macos", "macos", TargetEnvironment.HOST, "macos", ("arm64", "x86_64"), AppleSdk.MINIMUM_VERSIONS["macOS"]),
            platform="macos",
            slice="macos",
            sdk="macosx",
            capabilities=MAC_CAPABILITIES,
            shader_languages=("msl-macos",),
            xcframework_platform="macos",
            xcframework_variant=None,
            xcode_platform="macOS",
            folder="macos",
            frameworks="macOS",
            device_family="",
            products="",
            destination="generic/platform=macOS",
            family=None,
            description="A macOS app for this Mac and other Macs.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("catalyst", "catalyst", TargetEnvironment.HOST, "ios-maccatalyst", ("arm64", "x86_64"), CATALYST_MINIMUM),
            platform="catalyst",
            slice="ios-maccatalyst",
            sdk="macosx",
            capabilities=CATALYST_CAPABILITIES,
            shader_languages=("msl-ios",),
            xcframework_platform="ios",
            xcframework_variant="maccatalyst",
            xcode_platform="iOS",
            folder="ios",
            frameworks="macCatalyst",
            device_family="",
            products="-maccatalyst",
            destination="generic/platform=macOS,variant=Mac Catalyst",
            family=None,
            description="The iPad app as a Mac app with Mac Catalyst.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("ios", "ios", TargetEnvironment.DEVICE, "ios", ("arm64",), AppleSdk.MINIMUM_VERSIONS["iOS"]),
            platform="ios",
            slice="ios",
            sdk="iphoneos",
            capabilities=MOBILE_CAPABILITIES,
            shader_languages=("msl-ios",),
            xcframework_platform="ios",
            xcframework_variant=None,
            xcode_platform="iOS",
            folder="ios",
            frameworks="iOS",
            device_family="",
            products="-iphoneos",
            destination="generic/platform=iOS",
            family="iOS",
            description="An app for iPhones and iPads.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("ios-simulator", "ios", TargetEnvironment.SIMULATOR, "ios-simulator", ("arm64", "x86_64"), AppleSdk.MINIMUM_VERSIONS["iOS"]),
            platform="ios",
            slice="ios-simulator",
            sdk="iphonesimulator",
            capabilities=MOBILE_CAPABILITIES,
            shader_languages=("msl-ios-simulator",),
            xcframework_platform="ios",
            xcframework_variant="simulator",
            xcode_platform="iOS",
            folder="ios",
            frameworks="iOS",
            device_family="",
            products="-iphonesimulator",
            destination="generic/platform=iOS Simulator",
            family="iOS",
            description="The iPhone and iPad app on the simulators of Xcode.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("tvos", "tvos", TargetEnvironment.DEVICE, "tvos", ("arm64",), AppleSdk.MINIMUM_VERSIONS["tvOS"]),
            platform="tvos",
            slice="tvos",
            sdk="appletvos",
            capabilities=MOBILE_CAPABILITIES,
            shader_languages=("msl-ios",),
            xcframework_platform="tvos",
            xcframework_variant=None,
            xcode_platform="tvOS",
            folder="tvos",
            frameworks="tvOS",
            device_family="3",
            products="-appletvos",
            destination="generic/platform=tvOS",
            family="tvOS",
            description="An app for the Apple TV.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("tvos-simulator", "tvos", TargetEnvironment.SIMULATOR, "tvos-simulator", ("arm64", "x86_64"), AppleSdk.MINIMUM_VERSIONS["tvOS"]),
            platform="tvos",
            slice="tvos-simulator",
            sdk="appletvsimulator",
            capabilities=MOBILE_CAPABILITIES,
            shader_languages=("msl-ios-simulator",),
            xcframework_platform="tvos",
            xcframework_variant="simulator",
            xcode_platform="tvOS",
            folder="tvos",
            frameworks="tvOS",
            device_family="3",
            products="-appletvsimulator",
            destination="generic/platform=tvOS Simulator",
            family="tvOS",
            description="The Apple TV app on the simulators of Xcode.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("visionos", "visionos", TargetEnvironment.DEVICE, "xros", ("arm64",), AppleSdk.MINIMUM_VERSIONS["visionOS"]),
            platform="visionos",
            slice="xros",
            sdk="xros",
            capabilities=MOBILE_CAPABILITIES,
            shader_languages=("msl-ios",),
            xcframework_platform="xros",
            xcframework_variant=None,
            xcode_platform="visionOS",
            folder="visionos",
            frameworks="visionOS",
            device_family="7",
            products="-xros",
            destination="generic/platform=visionOS",
            family="visionOS",
            description="An app for the Apple Vision Pro.",
        ),
        XcodeTarget(
            target=XcodeTarget.target_of("visionos-simulator", "visionos", TargetEnvironment.SIMULATOR, "xros-simulator", ("arm64",), AppleSdk.MINIMUM_VERSIONS["visionOS"]),
            platform="visionos",
            slice="xros-simulator",
            sdk="xrsimulator",
            capabilities=MOBILE_CAPABILITIES,
            shader_languages=("msl-ios-simulator",),
            xcframework_platform="xros",
            xcframework_variant="simulator",
            xcode_platform="visionOS",
            folder="visionos",
            frameworks="visionOS",
            device_family="7",
            products="-xrsimulator",
            destination="generic/platform=visionOS Simulator",
            family="xrOS",
            description="The Apple Vision Pro app on the simulators of Xcode.",
        ),
    )

    @staticmethod
    def named(name: str) -> XcodeTarget:
        for target in ApplePlatform.ALL:
            if target.name == name:
                return target
        raise UnsupportedTargetError(f'The Apple backend has no target "{name}".')

    @staticmethod
    def of_slice(slice_name: str) -> XcodeTarget:
        for target in ApplePlatform.ALL:
            if target.slice == slice_name:
                return target
        raise UnsupportedTargetError(f'The Apple engine port has no slice "{slice_name}".')

    @staticmethod
    def of_system(system: str, environment: TargetEnvironment) -> XcodeTarget:
        """The target of the system and environment of a resolved target, which name exactly one Apple target."""
        for target in ApplePlatform.ALL:
            if (target.target.system, target.target.environment) == (system, environment):
                return target
        raise UnsupportedTargetError(f'The Apple backend has no target for "{system}" on "{environment.value}".')
