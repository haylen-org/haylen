from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.model.target import Target
from haylen.native.elf_static_part import ElfStaticPart
from haylen.native.library_build import LibraryBuild
from haylen.native.prefix_maps import PrefixMaps
from haylen.native.shared_engine_part import SharedEnginePart
from haylen.toolchains.linux_build import LinuxBuild
from haylen.toolchains.linux_toolchain import LinuxToolchain


class DesktopPrebuild:
    """Builds the engine part of a plugin for Windows or Linux on a machine of that system. A Linux app links a static library of one object whose only global symbol is the entry, which lld and the LLVM tools of the Linux toolchain make. A Windows app loads a DLL beside its executable and links its import library, since the objects of Windows keep no local form of a global symbol, and a DLL exports the entry alone."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        built = []
        for target, sdk in request.architectures:
            folder = request.folder / target.architecture
            if target.system == "windows":
                built.append(SharedEnginePart(self.context).build(request, target, sdk))
                continue
            maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
            options: list[object] = [f"-Dhaylen_DIR={sdk.file('cmake').as_posix()}", maps.project_include(folder)]
            built.append(self.linux(request, target, folder, options))
        return tuple(built)

    def linux(self, request: PrebuildRequest, target: Target, folder: Path, options: list[object]) -> PrebuiltLibrary:
        linux = LinuxBuild.of(self.context)
        options = [*options, *linux.options]
        output = LibraryBuild.build(self.context, request.source, f"haylen-plugin-{request.id}", f'{request.title} for "{target.architecture}"', folder, options, static=True, linux=linux)
        elf = ElfStaticPart(
            self.context.process,
            LinuxToolchain.tool(LinuxToolchain.LLD),
            LinuxToolchain.tool(LinuxToolchain.OBJCOPY),
            LinuxToolchain.tool(LinuxToolchain.ARCHIVER),
            LinuxToolchain.tool(LinuxToolchain.NM),
        )
        name = f"libhaylen-plugin-{request.id}.a"
        library = elf.localize(f'static library of {request.title} for "{target.architecture}"', output / name, request.entries, request.output / f"linux-{target.architecture}" / name)
        return PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, target, library)
