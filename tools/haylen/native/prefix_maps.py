from dataclasses import dataclass
from pathlib import Path

from haylen.cmake.cmake_app import CMakeApp
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct


@dataclass(frozen=True)
class PrefixMaps:
    """The maps of the folders of the machine to the fixed names that the compiles of an app write in their place, into the file names of `__FILE__` and of the debug information, for the compiles that the native tools of a backend make outside `haylen_add_app`, which maps its own: the SDK as `sdk/`, the folder of the product, with its generated project and the trees of its native tools, as `build/`, the folder of the app as `app/`, the folder of each plugin as `plugins/<id>/`, and the folder that a compile runs in as `.`. The deepest folder wins over the folders around it, so a plugin inside the folder of the app takes its own name."""

    # Each folder with its name, from the shallowest to the deepest.
    folders: tuple[tuple[str, str], ...]

    @staticmethod
    def of(product: ResolvedProduct, folders: ProductFolders) -> PrefixMaps:
        project = product.primary
        named = [(project.sdk.manifest.folder, "sdk"), (folders.root, "build"), (product.app.folder, "app"), *((plugin.folder, f"plugins/{plugin.id}") for plugin in project.plugins)]
        mapped: dict[str, str] = {}
        for folder, name in named:
            for path in (folder, folder.resolve()):
                mapped[path.as_posix().rstrip("/")] = name
        return PrefixMaps(tuple(sorted(mapped.items(), key=lambda item: len(item[0]))))

    @staticmethod
    def of_plugin(sdk: Path, plugin: Path, identifier: str, build: Path) -> PrefixMaps:
        """The maps of the compiles of the engine part of a plugin that `haylen plugin package` builds: the SDK as `sdk/`, the work folder as `build/` and the plugin as `plugins/<id>/`."""
        mapped: dict[str, str] = {}
        for folder, name in ((sdk, "sdk"), (build, "build"), (plugin, f"plugins/{identifier}")):
            for path in (folder, folder.resolve()):
                mapped[path.as_posix().rstrip("/")] = name
        return PrefixMaps(tuple(sorted(mapped.items(), key=lambda item: len(item[0]))))

    def clang(self, compile_folder: Path) -> list[str]:
        """The options of Clang, whose last map that matches a path wins and which maps whole file names, so each folder maps with its separator. The folder of the compiles maps as written and as resolved, since the tool that runs Clang may name it either way."""
        maps = [f"-ffile-prefix-map={folder}/={name}/" for folder, name in self.folders]
        compile_folders = dict.fromkeys(path.as_posix() for path in (compile_folder, compile_folder.resolve()))
        return [*(f"-fdebug-prefix-map={folder}=." for folder in compile_folders), *maps]

    def cmake(self, *, toolchain: bool) -> str:
        """The CMake text that gives every target of a directory and of the directories that it adds these maps, with the build tree of the project as the folder of the compiles, for every compiler but MSVC, which has no such option. With `toolchain`, which needs the CMake package of the SDK found, the maps also name the folder of the toolchain, as `haylen_toolchain_prefix_maps` of the SDK names it, which only the toolchains of Android and the web need, since the others lie in folders of the system."""
        maps = " ".join(CMakeApp.text(f"-ffile-prefix-map={folder}/={name}/") for folder, name in self.folders)
        lines = ["# The compiles name the folders of the machine by fixed names, which the tooling gives every compile of an app.", "if(NOT MSVC)"]
        if toolchain:
            lines += ["  haylen_toolchain_prefix_maps(toolchain_maps)", f'  add_compile_options(${{toolchain_maps}} "-fdebug-prefix-map=${{CMAKE_BINARY_DIR}}=." {maps})']
        else:
            lines.append(f'  add_compile_options("-fdebug-prefix-map=${{CMAKE_BINARY_DIR}}=." {maps})')
        lines.append("endif()")
        return "\n".join(lines)

    def project_include(self, folder: Path) -> str:
        """Writes the maps as the file that the option `CMAKE_PROJECT_INCLUDE` of CMake includes into a project that the tooling does not write, such as the project of a native library on Apple platforms and desktops, and returns that option."""
        folder.mkdir(parents=True, exist_ok=True)
        include = folder / "prefix-maps.cmake"
        include.write_text(self.cmake(toolchain=False) + "\n", encoding="utf-8")
        return f"-DCMAKE_PROJECT_INCLUDE={include.as_posix()}"

    def swift(self) -> list[str]:
        """The options of the Swift compiler, whose first map that matches a path wins and which maps the folder of each file apart from its name, so each folder maps without its separator. The debug information names the folder that each compile runs in as `.`, and the maps also apply to the search paths and options that a module keeps for the debugger, which the dSYM of an app carries."""
        options = ["-file-compilation-dir", ".", "-prefix-serialized-debugging-options"]
        for folder, name in reversed(self.folders):
            options += ["-file-prefix-map", f"{folder}={name}"]
        return options
