import shutil
from pathlib import Path
from typing import ClassVar

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.native_library import NativeLibrary
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_project import ResolvedProject
from haylen.native.prefix_maps import PrefixMaps
from haylen.native.xc_framework import XcFramework
from haylen.toolchains.apple_sdk import AppleSdk
from haylen.toolchains.linux_build import LinuxBuild


class HostNativeLibraries:
    """Places the native libraries of the app and its plugins that ship to the desktop of this machine in one folder, where the desktop player and the executables of desktop apps load them with `native.load`: a prebuilt file as it is, the macOS library of a prebuilt xcframework, or the shared library that the CMake project of a library builds against the SDK, whose target `haylen::native` gives it the headers of the engine and nlohmann/json. Desktops load every library dynamically."""

    SHARED_LIBRARIES: ClassVar[dict[str, str]] = {"macos": "lib{name}.dylib", "windows": "{name}.dll", "linux": "lib{name}.so"}

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def folder(folders: ProductFolders) -> Path:
        """The folder of a product where the player and the executables of desktop apps find the native libraries of the app and its plugins."""
        return folders.build / "native"

    def place(self, project: ResolvedProject, package: Path, builds: Path, folder: Path, maps: PrefixMaps) -> tuple[Path, ...]:
        """Builds or copies every library of a project into `folder`, which it empties first, with the CMake package of the SDK in `package`, the build trees of the libraries under `builds` and the folders of the machine mapped in their compiles, and returns the placed libraries."""
        Folders.remove(folder)
        folder.mkdir(parents=True)
        placed = []
        for library in project.native_libraries:
            if library.cmake is None:
                placed.append(HostNativeLibraries.copy_into(HostNativeLibraries.prebuilt(library, project.platform), folder))
                continue
            built = self.build(library.cmake, library.name, f'the native library "{library.name}"', project.platform, package, builds / library.name, maps)
            placed.append(HostNativeLibraries.copy_into(built, folder))
        return tuple(placed)

    def build(self, source: Path, target: str, title: str, platform: str, package: Path, folder: Path, maps: PrefixMaps) -> Path:
        """Configures the CMake project in `source` and builds its target as a shared library of that name, which `title` names in the steps, and returns the file it built."""
        output = folder / "out"
        command: list[object] = [
            "cmake",
            "-S",
            source,
            "-B",
            folder / "build",
            *CMakeTree.generator(),
            "-DCMAKE_BUILD_TYPE=Release",
            "-DBUILD_SHARED_LIBS=ON",
            CMakeTree.WITHOUT_MODULE_SCAN,
            f"-Dhaylen_DIR={package.as_posix()}",
            maps.project_include(folder),
        ]
        command += [f"-DCMAKE_{kind}_OUTPUT_DIRECTORY{suffix}={output.as_posix()}" for kind in ("LIBRARY", "ARCHIVE", "RUNTIME") for suffix in ("", "_RELEASE")]
        if Host.system() == "macos":
            command.append(f"-DCMAKE_OSX_DEPLOYMENT_TARGET={AppleSdk.MINIMUM_VERSIONS['macOS']}")
        linux = LinuxBuild.of(self.context)
        command += linux.options
        tree = CMakeTree(self.context, folder / "build")
        tree.clear_for(linux.compilers, linux.toolchain)
        self.context.terminal.step(f"Building {title} in `{Repository.shown(folder)}`")
        tree.configure(command, linux.environment(self.context))
        tree.build([target], "Release")

        name = HostNativeLibraries.SHARED_LIBRARIES[platform].format(name=target)
        built = output / name
        if not built.is_file():
            raise BuildError(f'The CMake target "{target}" of `{Repository.shown(source)}` built no "{name}" into `{Repository.shown(output)}`. Make the target a library of that name.')
        return built

    @staticmethod
    def prebuilt(library: NativeLibrary, platform: str) -> Path:
        """Returns the prebuilt file of a library for a platform, which an xcframework holds among its slices on macOS."""
        path = library.files[platform]
        if path.suffix != ".xcframework":
            return path
        library_path = XcFramework.library(path, "macos", None)
        if library_path is not None:
            return library_path
        raise InvalidManifestError(
            f'The xcframework `{Repository.shown(path)}` of the native library "{library.name}" has no slice of macOS. Add that slice, or leave "macos" out of the platforms of the library.'
        )

    @staticmethod
    def copy_into(source: Path, folder: Path) -> Path:
        """Copies a library file or bundle into a folder, keeping the links inside bundles."""
        destination = folder / source.name
        if source.is_dir():
            shutil.copytree(source, destination, symlinks=True)
        else:
            shutil.copy2(source, destination)
        return destination
