from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.model.tool_status import ToolStatus
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidNdk:
    """The pinned NDK inside the Android SDK, which the engine, its dependencies and the native libraries of apps build with, whatever other NDK the environment names, since the engine builds against its headers."""

    VERSION = "30.0.16248370"
    PACKAGE = f"ndk/{VERSION}"
    # The miniaudio library plays through AAudio from Android 8.1 on, and the engine builds it without OpenSL ES, like the `minSdk` of the Android library.
    MINIMUM_API = 27
    # The ABIs of the engine: 32-bit ARM keeps the Android TV devices that still run it, and `x86_64` serves emulators.
    ABIS = ("arm64-v8a", "armeabi-v7a", "x86_64")

    def __init__(self, sdk: AndroidSdk) -> None:
        self.sdk = sdk

    @property
    def folder(self) -> Path:
        candidate = self.sdk.folder / "ndk" / AndroidNdk.VERSION
        if not candidate.is_dir():
            raise MissingToolchainError(f'The Android NDK {AndroidNdk.VERSION} was not found in `{self.sdk.folder / "ndk"}`. Install it with "android sdk install {AndroidNdk.PACKAGE}".')
        return candidate

    @property
    def toolchain(self) -> Path:
        """The toolchain file of CMake, whose path names the version of the NDK."""
        return self.folder / "build" / "cmake" / "android.toolchain.cmake"

    def cmake_options(self, abi: str) -> list[str]:
        """The CMake options that build for one ABI with the NDK, which the engine and the native libraries of apps share."""
        return [
            f"-DCMAKE_TOOLCHAIN_FILE={self.toolchain.as_posix()}",
            f"-DANDROID_ABI={abi}",
            f"-DANDROID_PLATFORM=android-{AndroidNdk.MINIMUM_API}",
            "-DANDROID_STL=c++_static",
            "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
        ]

    def tool(self, name: str) -> Path:
        """A tool of the LLVM toolchain of the NDK for this machine, such as `ld.lld` or `llvm-objcopy`."""
        for host in sorted((self.folder / "toolchains" / "llvm" / "prebuilt").glob("*")):
            candidate = host / "bin" / Host.executable(name)
            if candidate.is_file():
                return candidate
        raise MissingToolchainError(f'The Android NDK {AndroidNdk.VERSION} in `{self.folder}` lacks "{name}". Install it again with "android sdk install {AndroidNdk.PACKAGE}".')

    def status(self) -> ToolStatus:
        sdk = self.sdk.find()
        candidate = sdk / "ndk" / AndroidNdk.VERSION if sdk else None
        if candidate is not None and candidate.is_dir():
            return ToolStatus(name="Android NDK", role=ToolStatus.Role.HOST, version=AndroidNdk.VERSION, path=candidate, problem=None, package=AndroidNdk.PACKAGE)
        problem = f'The Android NDK {AndroidNdk.VERSION} is not installed. Install it with "android sdk install {AndroidNdk.PACKAGE}".'
        return ToolStatus(name="Android NDK", role=ToolStatus.Role.HOST, version=None, path=None, problem=problem, package=AndroidNdk.PACKAGE)
