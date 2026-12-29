from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target
from haylen.native.prefix_maps import PrefixMaps
from haylen.toolchains.linux_build import LinuxBuild


class DesktopProjectOptions:
    """The CMake options that build a project of a plugin against the SDK of a desktop system on a machine of that system, such as its engine part as a shared library and its tests: the package of the SDK, the maps of the folders of the machine, the architecture and the oldest system version of macOS, and the compilers and the sysroot of the Linux toolchain."""

    @staticmethod
    def of(context: ToolingContext, target: Target, sdk: SelectedSdk, maps: PrefixMaps, folder: Path) -> tuple[list[object], LinuxBuild]:
        """The options of a project that builds in `folder`, with the compilers and the sysroot that a Linux tree starts again with when they change."""
        options: list[object] = [f"-Dhaylen_DIR={sdk.file('cmake').as_posix()}", maps.project_include(folder)]
        if target.system == "macos":
            options += [f"-DCMAKE_OSX_ARCHITECTURES={target.architecture}", f"-DCMAKE_OSX_DEPLOYMENT_TARGET={target.minimum_system_version}"]
        linux = LinuxBuild.of(context) if target.system == "linux" else LinuxBuild()
        return [*options, *linux.options], linux
