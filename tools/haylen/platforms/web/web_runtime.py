from pathlib import Path

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.tooling_context import ToolingContext
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.platforms.web.web_project import WebProject
from haylen.toolchains.emscripten import Emscripten


class WebRuntime:
    """The runtime of the page that a Release build and a C++ app link with Emscripten from the CMake project of the site against the web SDK, in place of the prebuilt web player, with the symbol map and the source map that `haylen_add_app` keeps beside it."""

    # The symbol map and the source map of the runtime of a release, named after the page and the module that it links.
    SYMBOL_FILES = ("haylen.html.symbols", "haylen.wasm.map")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def link(self, prepared: PreparedProject) -> Path:
        """Links the runtime of the page with Emscripten and returns the folder of its files."""
        configuration = prepared.product.configuration.value
        tree = CMakeTree.of_product(self.context, prepared.folders)
        tree.clear_for(None)
        if not tree.configured or Emscripten.is_stale(tree.folder):
            command = ["cmake", "-S", prepared.project / WebProject.RUNTIME, "-B", tree.folder, "-G", "Ninja", f"-DCMAKE_BUILD_TYPE={configuration}", CMakeTree.WITHOUT_MODULE_SCAN]
            tree.configure_for_web(command)
        self.context.terminal.step(f'Linking the runtime of the page of "{prepared.product.app.name}"')
        tree.build(["haylen"], configuration)
        return tree.folder / "bin" / "haylen"

    def symbol_files(self, folders: ProductFolders) -> dict[str, Path]:
        """The symbol map and the source map of the runtime that the last link made, by their names."""
        built = CMakeTree.of_product(self.context, folders).folder / "symbols" / "haylen"
        return {name: built / name for name in WebRuntime.SYMBOL_FILES}
