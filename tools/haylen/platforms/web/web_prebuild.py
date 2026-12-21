import shutil

from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.library_build import LibraryBuild
from haylen.native.prefix_maps import PrefixMaps
from haylen.toolchains.emscripten import Emscripten


class WebPrebuild:
    """Builds the engine part of a plugin for the web as a static archive of WebAssembly objects, which the runtime of a page links. No tool makes a symbol of a WebAssembly object local, so every global symbol that the archive defines besides the entry lies in the C++ namespace of the plugin, its id with underscores, which the build checks with the `llvm-nm` of Emscripten."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        name = f"libhaylen-plugin-{request.id}.a"
        built = []
        for target, sdk in request.architectures:
            folder = request.folder / target.architecture
            maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
            options: list[object] = [f"-Dhaylen_DIR={sdk.file('cmake').as_posix()}", maps.project_include(folder)]
            output = LibraryBuild.build(self.context, request.source, f"haylen-plugin-{request.id}", f"{request.title} for the web", folder, options, static=True, web=True)
            title = f"static library of {request.title} for the web"
            EnginePartSymbols.check_bitcode(title, output / name)
            symbols = EnginePartSymbols.parse(self.context.process.capture([Emscripten.tool("llvm-nm"), "-P", "-g", output / name]))
            EnginePartSymbols.check(title, output / name, symbols, request.entry, namespace=EnginePartSymbols.namespace(request.id))
            library = request.output / f"web-{target.architecture}" / name
            library.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(output / name, library)
            built.append(PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, target, library))
        return tuple(built)
