import shutil
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target
from haylen.native.desktop_project_options import DesktopProjectOptions
from haylen.native.elf_static_part import ElfStaticPart
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.library_build import LibraryBuild
from haylen.native.pe_file import PeFile
from haylen.native.prefix_maps import PrefixMaps
from haylen.toolchains.linux_toolchain import LinuxToolchain


class SharedEnginePart:
    """Builds the engine part of a plugin as the shared library of a desktop system on a machine of that system, which exports the entry alone: the library that the desktop player and `haylen-headless` load on macOS, Windows and Linux, and the DLL beside the executable of a Windows app, with its import library, which the app links. It writes the files into `<system>-<architecture>/` of the folder of the binaries."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest, target: Target, sdk: SelectedSdk) -> PrebuiltLibrary:
        folder = request.folder / f"shared-{target.architecture}"
        maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
        options, linux = DesktopProjectOptions.of(self.context, target, sdk, maps, folder)
        name = f"haylen-plugin-{request.id}"
        output = LibraryBuild.build(self.context, request.source, name, f'{request.title} for "{target.system}" on "{target.architecture}"', folder, options, static=False, linux=linux)

        file = HostNativeLibraries.SHARED_LIBRARIES[target.system].format(name=name)
        title = f'shared library of {request.title} for "{target.system}" on "{target.architecture}"'
        self.check(title, output / file, target.system, request.entries)
        destination = request.output / f"{target.system}-{target.architecture}"
        destination.mkdir(parents=True, exist_ok=True)
        shutil.copy2(output / file, destination / file)
        if target.system != "windows":
            return PrebuiltLibrary(PrebuiltEnginePart.Kind.SHARED, target, destination / file)
        shutil.copy2(output / f"{name}.lib", destination / f"{name}.lib")
        return PrebuiltLibrary(PrebuiltEnginePart.Kind.SHARED, target, destination / file, destination / f"{name}.lib")

    def check(self, title: str, library: Path, system: str, entries: tuple[str, ...]) -> None:
        """Checks the symbols of the library with the tools of its system: the export table of a DLL, the dynamic symbols of an ELF library and the external symbols of a Mach-O library."""
        if system == "windows":
            dll = PeFile.read(library)
            if not dll.is_wide:
                raise BuildError(f"The file `{Repository.shown(library)}` is a 32-bit DLL, and Haylen builds x64 and ARM64 on Windows. Build it for one of them.")
            EnginePartSymbols.check_exports(title, library, dll.exports(), entries)
            return
        if system == "linux":
            nm = LinuxToolchain.tool(LinuxToolchain.NM)
            ElfStaticPart(self.context.process, LinuxToolchain.tool(LinuxToolchain.LLD), LinuxToolchain.tool(LinuxToolchain.OBJCOPY), LinuxToolchain.tool(LinuxToolchain.ARCHIVER), nm).check_shared(
                title, library, entries
            )
            return
        symbols = EnginePartSymbols.parse(self.context.process.capture(["xcrun", "nm", "-P", "-g", library]), underscored=True)
        EnginePartSymbols.check(title, library, symbols, entries)
