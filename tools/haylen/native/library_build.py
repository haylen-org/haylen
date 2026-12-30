from pathlib import Path

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.linux_build import LinuxBuild


class LibraryBuild:
    """Builds one target of a CMake project that the tooling does not write, such as the engine part of a plugin that `haylen plugin package` builds for a target, as a static or shared library of the Release configuration into the folder `out` of its work folder, with the options of the toolchain of the target and through `emcmake` for the web."""

    @staticmethod
    def build(context: ToolingContext, source: Path, target: str, title: str, folder: Path, options: list[object], *, static: bool, web: bool = False, linux: LinuxBuild | None = None) -> Path:
        """Configures and builds the target and returns the folder of its outputs, starting the tree again when the Linux toolchain that the options name changed."""
        output = folder / "out"
        tree = CMakeTree(context, folder / "build")
        command: list[object] = [
            "cmake",
            "-S",
            source,
            "-B",
            tree.folder,
            *CMakeTree.generator(),
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DBUILD_SHARED_LIBS={'OFF' if static else 'ON'}",
            CMakeTree.WITHOUT_MODULE_SCAN,
            *options,
        ]
        command += [f"-DCMAKE_{kind}_OUTPUT_DIRECTORY{suffix}={output.as_posix()}" for kind in ("LIBRARY", "ARCHIVE", "RUNTIME") for suffix in ("", "_RELEASE")]
        context.terminal.step(f"Building {title}")
        linux = linux or LinuxBuild()
        tree.clear_for(linux.compilers, linux.toolchain)
        if web:
            tree.configure_for_web(command)
        else:
            tree.configure(command, linux.environment(context))
        tree.build([target], "Release")
        return output
