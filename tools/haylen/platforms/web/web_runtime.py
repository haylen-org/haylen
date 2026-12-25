from pathlib import Path

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_kind import AppKind
from haylen.model.configuration import Configuration
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.web.web_project import WebProject
from haylen.resolution.product_contributions import ProductContributions
from haylen.toolchains.emscripten import Emscripten


class WebRuntime:
    """The runtime of the page that every build of an app links with Emscripten from the CMake project of the site against the web SDK, with the symbol map and the source map that `haylen_add_app` keeps beside it. The checks of the web give their apps the runtime of the web player of the same SDK instead, which plays any app whose runtime holds nothing of its own."""

    # The symbol map and the source map of the runtime of a release, named after the page and the module that it links.
    SYMBOL_FILES = ("haylen.html.symbols", "haylen.wasm.map")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def files(self, prepared: PreparedProject) -> Path:
        """Returns the folder of the files of the runtime: that of the web player of the SDK that the app builds against, for a request that asks for it, and otherwise the one that the app links."""
        product = prepared.product
        if not product.request.player_runtime:
            return self.link(prepared)
        own = WebRuntime.own_part(product)
        if own is not None:
            raise UnsupportedTargetError(f'The site of "{product.app.name}" cannot take the runtime of the web player, since its own runtime holds {own}.')
        return product.primary.sdk.file("player")

    @staticmethod
    def own_part(product: ResolvedProduct) -> str | None:
        """What makes the runtime of the app another one than that of the web player, or none."""
        parts = {
            "the bootstrap of its release": product.configuration is Configuration.RELEASE,
            "code of its own": product.app.kind is not AppKind.LUA or product.app.runtime is not None,
            "the engine parts of its plugins": bool(product.primary.engine_parts),
            "the libraries of its plugins": bool(ProductContributions.libraries(product.primary)),
            "the plugins of the engine that it chooses": bool({"add", "remove"} & set(product.app.section("engine"))),
        }
        return next((part for part, held in parts.items() if held), None)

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
