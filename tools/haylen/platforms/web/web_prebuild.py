import shutil
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.sdk_slice import SdkSlice
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.library_build import LibraryBuild
from haylen.native.prefix_maps import PrefixMaps
from haylen.platforms.web.web_exports import WebExports
from haylen.toolchains.emscripten import Emscripten


class WebPrebuild:
    """Builds the engine part of a plugin for the web twice. The static archive of WebAssembly objects is what the runtime of a built app links in. No tool makes a symbol of a WebAssembly object local, so every global symbol that the archive defines besides the entry lies in the C++ namespace of the plugin, its id with underscores and the ending `_plugin`, which the build checks with the `llvm-nm` of Emscripten. The side module, which the dynamic runtime of the web SDK loads in a web editor, compiles the same sources as position-independent code and exports the entry alone, and it imports only what the dynamic runtime of the SDK exports, so its build needs the slice of the dynamic runtime in the SDK and stops without it."""

    # The settings of the link of a side module, which match the exceptions, the `longjmp` and the optimization of the runtime that loads it.
    SIDE_MODULE = ("-sSIDE_MODULE=2", "-O2", "-fwasm-exceptions", "-sSUPPORT_LONGJMP=wasm")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        built = []
        for target, sdk in request.architectures:
            exports = WebExports.read(WebPrebuild.exports(sdk, target))
            folder = request.folder / target.architecture
            maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
            options: list[object] = [f"-Dhaylen_DIR={sdk.file('cmake').as_posix()}", maps.project_include(folder)]
            archive = self.build_archive(request, folder, options)
            library = request.output / f"web-{target.architecture}" / archive.name
            library.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(archive, library)
            built.append(PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, target, library))

            module = self.build_side_module(request, folder / "dynamic", [*options, "-DCMAKE_POSITION_INDEPENDENT_CODE=ON", "-DCMAKE_C_FLAGS=-fPIC", "-DCMAKE_CXX_FLAGS=-fPIC"])
            imports = [symbol.name for symbol in EnginePartSymbols.parse(self.context.process.capture([Emscripten.tool("llvm-nm"), "-P", "-g", "-u", module]))]
            WebExports.check(f"side module of {request.title}", module, imports, exports)
            shipped = library.parent / module.name
            shutil.copy2(module, shipped)
            built.append(PrebuiltLibrary(PrebuiltEnginePart.Kind.SHARED, target, shipped))
        return tuple(built)

    @staticmethod
    def exports(sdk: SelectedSdk, target: Target) -> Path:
        """The list of the exports of the dynamic runtime that the SDK of the slice holds next to it, which only `haylen sdk build` with `--dynamic-runtime` builds."""
        for candidate in sdk.manifest.slices:
            if candidate.linkage is SdkSlice.Linkage.DYNAMIC and target.architecture in candidate.architectures:
                return sdk.manifest.path(candidate.files["exports"])
        raise BuildError(
            f'The web SDK `{Repository.shown(sdk.manifest.folder)}` holds no dynamic runtime, whose exports the side module of a plugin must import alone. Build it with "haylen sdk build --target web --dynamic-runtime --config {sdk.manifest.configuration.value}".'
        )

    def build_archive(self, request: PrebuildRequest, folder: Path, options: list[object]) -> Path:
        """Builds the archive in `folder` and checks that it holds no bitcode and that its globals lie in the namespace of the plugin."""
        output = LibraryBuild.build(self.context, request.source, f"haylen-plugin-{request.id}", f"{request.title} for the web", folder, options, static=True, web=True)
        archive = output / f"libhaylen-plugin-{request.id}.a"
        title = f"static library of {request.title} for the web"
        EnginePartSymbols.check_bitcode(title, archive)
        symbols = EnginePartSymbols.parse(self.context.process.capture([Emscripten.tool("llvm-nm"), "-P", "-g", archive]))
        EnginePartSymbols.check(title, archive, symbols, request.entries, namespace=EnginePartSymbols.namespace(request.id))
        return archive

    def build_side_module(self, request: PrebuildRequest, folder: Path, options: list[object]) -> Path:
        """Links the position-independent archive into a side module that exports its entries alone, the names that the dynamic runtime preloads."""
        archive = self.build_archive(request, folder, options)
        module = folder / f"libhaylen-plugin-{request.id}.so"
        self.context.terminal.step(f"Linking the side module of {request.title}")
        command: list[object] = [
            Emscripten.emcc(),
            *WebPrebuild.SIDE_MODULE,
            "-sEXPORTED_FUNCTIONS=" + ",".join(f"_{entry}" for entry in request.entries),
            "-Wl,--whole-archive",
            archive,
            "-Wl,--no-whole-archive",
            "-o",
            module,
        ]
        self.context.process.run(command)
        return module
