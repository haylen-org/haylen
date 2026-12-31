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
from haylen.native.linked_archives import LinkedArchives
from haylen.native.prefix_maps import PrefixMaps
from haylen.native.side_module import SideModule
from haylen.native.web_exports import WebExports
from haylen.toolchains.emscripten import Emscripten


class WebPrebuild:
    """Builds the engine part of a plugin for the web twice. The static library is what the runtime of a built app links in: `wasm-ld -r` joins the objects of the part, with those that they call of the static libraries that the part links, into one object. No tool makes a symbol of a WebAssembly object local, so every global symbol of that object besides the entry carries the namespace of the plugin, its id with underscores and the ending `_plugin`, which the build checks with the `llvm-nm` of Emscripten. The side module, which the dynamic runtime of the web SDK loads in a web editor, links the same sources, compiled as position-independent code, and exports the entry alone, and it imports only what the dynamic runtime of the SDK exports, so its build needs the slice of the dynamic runtime in the SDK and stops without it."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        built = []
        for target, sdk in request.architectures:
            exports = WebExports.read(WebPrebuild.exports(sdk, target))
            folder = request.folder / target.architecture
            maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
            options: list[object] = [f"-Dhaylen_DIR={sdk.file('cmake').as_posix()}", maps.project_include(folder)]
            library = self.build_static_library(request, folder, options, request.output / f"web-{target.architecture}")
            built.append(PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, target, library))

            module = self.build_side_module(request, folder / "dynamic", [*options, "-DCMAKE_POSITION_INDEPENDENT_CODE=ON", "-DCMAKE_C_FLAGS=-fPIC", "-DCMAKE_CXX_FLAGS=-fPIC"])
            WebExports.check(f"side module of {request.title}", module, SideModule.needs(module), exports)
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

    def build_archives(self, request: PrebuildRequest, folder: Path, options: list[object]) -> tuple[Path, list[Path]]:
        """Builds the library of the part in `folder` and returns it with the static libraries that the part links, once none of them holds bitcode."""
        output = LibraryBuild.build(self.context, request.source, f"haylen-plugin-{request.id}", f"{request.title} for the web", folder, options, static=True, web=True)
        archive = output / f"libhaylen-plugin-{request.id}.a"
        linked = LinkedArchives.of(archive)
        for library in (archive, *linked):
            EnginePartSymbols.check_bitcode(WebPrebuild.title(request), library)
        return archive, linked

    def build_static_library(self, request: PrebuildRequest, folder: Path, options: list[object], destination: Path) -> Path:
        """Joins the objects into one, archives it into the folder of the binaries and refuses a global symbol that another library of the page may define too."""
        archive, linked = self.build_archives(request, folder, options)
        joined = folder / "joined.o"
        self.context.process.run([Emscripten.tool("wasm-ld"), "-r", "--whole-archive", archive, "--no-whole-archive", *linked, "-o", joined])

        library = destination / archive.name
        library.parent.mkdir(parents=True, exist_ok=True)
        library.unlink(missing_ok=True)
        self.context.process.run([Emscripten.tool("llvm-ar"), "rcs", library, joined])
        symbols = EnginePartSymbols.parse(self.context.process.capture([Emscripten.tool("llvm-nm"), "-P", "-g", library]))
        EnginePartSymbols.check(WebPrebuild.title(request), library, symbols, request.entries, namespace=EnginePartSymbols.namespace(request.id))
        return library

    @staticmethod
    def title(request: PrebuildRequest) -> str:
        return f"static library of {request.title} for the web"

    def build_side_module(self, request: PrebuildRequest, folder: Path, options: list[object]) -> Path:
        """Links the position-independent libraries into a side module that exports its entries alone, the names that the dynamic runtime preloads."""
        archive, linked = self.build_archives(request, folder, options)
        module = folder / f"libhaylen-plugin-{request.id}.so"
        self.context.terminal.step(f"Linking the side module of {request.title}")
        return SideModule.link(self.context, ["-Wl,--whole-archive", archive, "-Wl,--no-whole-archive", *linked], request.entries, module)
