from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.native.side_module import SideModule
from haylen.native.web_exports import WebExports
from haylen.toolchains.emscripten import Emscripten


class SideModuleCheck:
    """The check that a main module of the web keeps what its side modules need: it links the small program of `engine/tests/data/web-side-module` in the Release configuration through the CMake function that links the dynamic runtime of the web SDK, with a side module that links as the engine part of a plugin does, and runs it in the Node of Emscripten. It takes seconds, where the dynamic runtime itself compiles the whole engine again."""

    PROJECT = Repository.ENGINE / "tests" / "data" / "web-side-module"
    MAIN_MODULE = Repository.ENGINE / "cmake" / "haylen-web-main-module.cmake"
    TARGET = "web-side-module"
    ANSWER = "The side module answered 41."
    # The seconds that the program may run.
    SECONDS = 60.0

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self) -> None:
        self.context.terminal.step("Running the side module check of the web in Node")
        folder = Repository.BUILD / "tests" / SideModuleCheck.TARGET
        Folders.remove(folder)
        folder.mkdir(parents=True)
        Emscripten.install(self.context)
        module = SideModule.link(self.context, ["-std=c++20", "-fPIC", SideModuleCheck.PROJECT / "Part.cpp"], ("haylen_side_module_part",), folder / "part.so")
        exports = folder / WebExports.FILE
        names = WebExports.of([], WebExports.cxx_library(self.context))
        WebExports.write(exports, names)

        tree = CMakeTree(self.context, folder / "build")
        options = (f"-DHAYLEN_MAIN_MODULE={SideModuleCheck.MAIN_MODULE.as_posix()}", f"-DSIDE_MODULE={module.as_posix()}", f"-DEXPORTS={exports.as_posix()}")
        tree.configure_for_web(["cmake", "-S", SideModuleCheck.PROJECT, "-B", tree.folder, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", CMakeTree.WITHOUT_MODULE_SCAN, *options])
        tree.build([SideModuleCheck.TARGET], "Release")
        WebExports.check("side module of the check", module, SideModule.needs(module), frozenset(WebExports.offered(names, tree.folder / f"{SideModuleCheck.TARGET}.wasm")))

        answer = self.context.process.attempt([Emscripten.node(), tree.folder / f"{SideModuleCheck.TARGET}.js"], seconds=SideModuleCheck.SECONDS)
        if answer.code != 0 or answer.text.strip() != SideModuleCheck.ANSWER:
            raise BuildError("The main module of the side module check of the web did not run its side module. Its output follows.", details=f"{answer.text}{answer.error_text}".strip())
        self.context.terminal.success("The main module kept every export that a side module needs, which ran its code in it.")
