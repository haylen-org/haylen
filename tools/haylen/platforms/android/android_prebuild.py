from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.native.elf_static_part import ElfStaticPart
from haylen.native.library_build import LibraryBuild
from haylen.native.prefix_maps import PrefixMaps
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidPrebuild:
    """Builds the engine part of a plugin for Android as one static library for each ABI, which the external native build of an app links into `haylen-app`: the NDK compiles it against the SDK of the ABI, and its LLVM tools join its objects into one whose only global symbol is the entry."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        ndk = AndroidNdk(AndroidSdk(self.context.environment))
        elf = ElfStaticPart(self.context.process, ndk.tool("ld.lld"), ndk.tool("llvm-objcopy"), ndk.tool("llvm-ar"), ndk.tool("llvm-nm"))
        name = f"libhaylen-plugin-{request.id}.a"
        built = []
        for target, sdk in request.architectures:
            folder = request.folder / target.abi
            maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
            options: list[object] = [f"-Dhaylen_DIR={sdk.file(AndroidPlatform.CMAKE_FILE).as_posix()}", *ndk.cmake_options(target.abi), maps.project_include(folder)]
            output = LibraryBuild.build(self.context, request.source, f"haylen-plugin-{request.id}", f'{request.title} for "{target.abi}"', folder, options, static=True)
            library = elf.localize(f'static library of {request.title} for "{target.abi}"', output / name, request.entries, request.output / f"android-{target.abi}" / name)
            built.append(PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, target, library))
        return tuple(built)
