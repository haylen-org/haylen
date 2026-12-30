from dataclasses import replace
from types import MappingProxyType

from haylen.core.tooling_context import ToolingContext
from haylen.core.version import Version
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.native.engine_part_symbols import EnginePartSymbols
from haylen.native.library_build import LibraryBuild
from haylen.native.prefix_maps import PrefixMaps
from haylen.platforms.apple.apple_archives import AppleArchives
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_sdk_files import AppleSdkFiles
from haylen.toolchains.apple_sdk import AppleSdk


class ApplePrebuild:
    """Builds the engine part of a plugin for an Apple target as one static library that holds every architecture of the slice of the target: Xcode compiles it against `Haylen.xcframework` for each architecture, `ld -r` joins the objects of each one, with those that it calls of the static libraries that the part links, into one object that exports the entry alone, and `lipo` joins the architectures."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        xcode = ApplePlatform.named(request.target)
        name = f"libhaylen-plugin-{request.id}.a"
        title = f'static library of {request.title} for "{request.target}"'
        sdk_version = self.context.process.capture(["xcrun", "--sdk", xcode.sdk, "--show-sdk-version"]).strip()
        thin = []
        for target, sdk in request.architectures:
            architecture = target.architecture
            folder = request.folder / architecture
            maps = PrefixMaps.of_plugin(sdk.manifest.folder, request.plugin, request.id, request.folder)
            options: list[object] = [f"-Dhaylen_DIR={sdk.file(AppleSdkFiles.CMAKE).as_posix()}", *AppleSdk.cmake_options(xcode.slice, architecture), maps.project_include(folder)]
            output = LibraryBuild.build(self.context, request.source, f"haylen-plugin-{request.id}", f'{request.title} for "{request.target}" on "{architecture}"', folder, options, static=True)
            linked = AppleArchives.linked(output / name)
            for archive in (output / name, *linked):
                EnginePartSymbols.check_bitcode(title, archive)
            joined = folder / "joined.o"
            exported = [option for entry in request.entries for option in ("-exported_symbol", f"_{entry}")]

            # The linker reads the platform from an object file on its command line and never from the objects of a library, so a link of the library alone names it.
            platform = ("-platform_version", xcode.linker_platform, target.minimum_system_version, sdk_version)
            self.context.process.run(["xcrun", "ld", "-r", "-arch", architecture, *platform, "-force_load", output / name, *linked, *exported, "-o", joined])
            local = folder / name
            local.unlink(missing_ok=True)
            self.context.process.run(["xcrun", "libtool", "-static", "-o", local, joined])
            symbols = EnginePartSymbols.parse(self.context.process.capture(["xcrun", "nm", "-P", "-g", "-arch", architecture, local]), underscored=True)
            EnginePartSymbols.check(title, local, symbols, request.entries)
            thin.append(local)

        library = request.output / f"{xcode.slice}" / name
        library.parent.mkdir(parents=True, exist_ok=True)
        library.unlink(missing_ok=True)
        self.context.process.run(["lipo", "-create", *thin, "-output", library])
        first = request.architectures[0][0]
        architectures = MappingProxyType({target.architecture: target.abi for target, _ in request.architectures})
        minimum = max(Version.parse(target.minimum_system_version) for target, _ in request.architectures)
        return (PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, replace(first, architectures=architectures, minimum_system_version=minimum.text), library),)
