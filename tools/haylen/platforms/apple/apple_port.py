import dataclasses
import json
import plistlib
import shutil
from dataclasses import dataclass
from pathlib import Path
from types import MappingProxyType

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.engine_sdk_tree import EngineSdkTree
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.model.configuration import Configuration
from haylen.model.environment_report import EnvironmentReport
from haylen.model.operation import Operation
from haylen.model.port_description import PortDescription
from haylen.model.sdk_join_request import SdkJoinRequest
from haylen.model.sdk_license import SdkLicense
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.platforms.apple.apple_framework_check import AppleFrameworkCheck
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_sdk_files import AppleSdkFiles
from haylen.platforms.apple.apple_symbol_check import AppleSymbolCheck
from haylen.platforms.apple.xcode_target import XcodeTarget
from haylen.platforms.apple.xcode_tools import XcodeTools
from haylen.sdk.sdk_folder import SdkFolder
from haylen.toolchains.apple_sdk import AppleSdk


class ApplePort(EnginePort):
    """The engine port of the Apple platforms, which builds the slices of the Apple SDK, one per system and environment: the engine and the runtime of every architecture of a slice merged in its `libhaylen.a` and the Lua layer with the Lua player in its `libhaylen-lua.a`, joined with `lipo` and gathered into `Haylen.xcframework` and `HaylenLua.xcframework`, both signed ad hoc so Xcode takes them as signed. The SDK folder keeps the slices that it holds of the same engine sources and configuration, so building one slice later adds it to the frameworks, and SDKs that hold different slices, such as SDKs that several machines built side by side, join into one. The SDK holds the headers, the CMake package of native libraries, the settings of Apple projects, the privacy manifest of the engine and the Swift helpers of the bridge."""

    NAME = "apple"
    VERSION = Repository.engine_version()
    TOOLS = ("xcodebuild", "cmake", "ninja", "haylen-shaderc")
    BUILD = "haylen-framework"
    FRAMEWORK_COMPONENT = "haylen-framework"
    SDK_COMPONENT = "haylen-sdk"

    @dataclass(frozen=True)
    class Slice:
        """The files of a slice that goes into the SDK: its library and its Lua layer, its architectures, its shader packages of 3D and its licenses, whose files are whole paths."""

        target: XcodeTarget
        library: Path
        lua: Path
        architectures: tuple[str, ...]
        shaders: Path
        licenses: tuple[SdkLicense, ...]

    def describe(self) -> PortDescription:
        targets = tuple(target.engine_target() for target in ApplePlatform.ALL)
        return PortDescription(
            name=ApplePort.NAME, contract=Contract.ENGINE_PORT, version=ApplePort.VERSION, targets=targets, tools=ApplePort.TOOLS, host_tools=(), operations=frozenset({Operation.JOIN})
        )

    def check_environment(self, target: str) -> EnvironmentReport:
        if Host.system() != "macos":
            return EnvironmentReport(tools=(), problems=(f'The engine port "{ApplePort.NAME}" builds the Apple SDK only on macOS, and this machine runs "{Host.system()}".',))
        apple = ApplePlatform.of_slice(target)
        tools = [XcodeTools.xcode(self.context.process), XcodeTools.sdk(self.context.process, apple.sdk, apple.xcode_platform), *XcodeTools.host_tools(self.context.process)]
        return EnvironmentReport(tools=tuple(tools), problems=())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        targets = [ApplePlatform.of_slice(name) for name in request.targets]
        folder = SdkFolder(request.folder, ApplePort.NAME, ApplePort.VERSION, request.revision, request.configuration)
        folder.begin()
        kept = folder.kept()
        configuration = request.configuration.value

        built: dict[str, ApplePort.Slice] = {}
        component: Path | None = None
        for target in targets:
            architectures = ApplePort.architectures(target, request.architectures)
            components = [self.build_architecture(target, architecture, configuration) for architecture in architectures]
            component = component or components[0]
            joined = Repository.ENGINE_BUILDS / f"apple-{target.slice}-{configuration.lower()}"
            library = self.join([path / "lib" / AppleSdkFiles.LIBRARY_NAME for path in components], joined / AppleSdkFiles.LIBRARY_NAME)
            self.check_frameworks(target, library, components[0])
            self.check_symbols(target, library)
            lua = self.join([path / "lib" / AppleSdkFiles.LUA_LIBRARY_NAME for path in components], joined / AppleSdkFiles.LUA_LIBRARY_NAME)
            licenses = ApplePort.located(components[0], SdkLicense.installed(components[0], components[0]))
            built[target.slice] = ApplePort.Slice(target, library, lua, architectures, components[0] / SdkSlice.SHADERS_FOLDER, licenses)
        if component is None:
            raise UnsupportedTargetError("The request names no slice of the Apple SDK to build.")
        installed = self.install_headers(component.parent, configuration)

        # The libraries of the slices that stay come out of the frameworks before they are made again.
        staging = request.folder.parent / f"{request.folder.name}.slices"
        Folders.remove(staging)
        slices: dict[str, ApplePort.Slice] = {}
        for entry in kept.slices if kept else ():
            target = ApplePlatform.of_system(entry.system, entry.environment)
            if target.slice in built:
                continue
            copy = staging / target.slice
            copy.mkdir(parents=True)
            library = shutil.copy2(request.folder / entry.libraries[SdkSlice.ENGINE], copy / AppleSdkFiles.LIBRARY_NAME)
            lua = shutil.copy2(request.folder / entry.libraries[SdkSlice.LUA], copy / AppleSdkFiles.LUA_LIBRARY_NAME)
            shaders = Path(shutil.copytree(request.folder / entry.files[SdkSlice.SHADERS], copy / SdkSlice.SHADERS))
            licenses = ApplePort.copy_licenses(copy, SdkLicense.FOLDER.name, ApplePort.located(request.folder, entry.licenses))
            slices[target.slice] = ApplePort.Slice(target, Path(library), Path(lua), entry.architectures, shaders, ApplePort.located(copy, licenses))
        slices |= built

        shared = ApplePort.install_shared(request.folder, installed, component)
        manifest = self.create_sdk(request.folder, request.revision, request.configuration, slices, installed / "include", shared)
        Folders.remove(staging)
        return manifest

    def join_sdks(self, request: SdkJoinRequest) -> SdkManifest:
        """Gathers the slices of the SDKs into the frameworks of a new SDK, with the shared files of the first SDK, which every SDK of the same engine sources holds alike."""
        sources = {manifest.folder for manifest in request.manifests}
        if request.folder.resolve() in sources:
            raise InvalidOptionError(f"The joined SDK goes into `{Repository.shown(request.folder)}`, which holds one of the SDKs to join. Name another folder.")

        slices: dict[str, ApplePort.Slice] = {}
        for manifest in request.manifests:
            for entry in manifest.slices:
                target = ApplePlatform.of_system(entry.system, entry.environment)
                if target.slice in slices:
                    raise UnsupportedTargetError(f'More than one of the SDKs to join holds the slice "{target.slice}". Join SDKs that hold different slices.')
                library = manifest.folder / entry.libraries[SdkSlice.ENGINE]
                lua = manifest.folder / entry.libraries[SdkSlice.LUA]
                licenses = ApplePort.located(manifest.folder, entry.licenses)
                slices[target.slice] = ApplePort.Slice(target, library, lua, entry.architectures, manifest.folder / entry.files[SdkSlice.SHADERS], licenses)

        first = request.manifests[0]
        Folders.remove(request.folder)
        request.folder.mkdir(parents=True)
        shared: dict[str, str] = {}
        for name, relative in first.files.items():
            if name in (AppleSdkFiles.FRAMEWORK, AppleSdkFiles.LUA):
                continue
            source = first.folder / relative
            if source.is_dir():
                shutil.copytree(source, request.folder / relative)
            else:
                (request.folder / relative).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source, request.folder / relative)
            shared[name] = relative
        shared[AppleSdkFiles.FRAMEWORK] = AppleSdkFiles.FRAMEWORK_NAME
        shared[AppleSdkFiles.LUA] = AppleSdkFiles.LUA_NAME
        return self.create_sdk(request.folder, first.revision, first.configuration, slices, first.file(AppleSdkFiles.INCLUDE), shared)

    def create_sdk(self, folder: Path, revision: str, configuration: Configuration, slices: dict[str, ApplePort.Slice], include: Path, shared: dict[str, str]) -> SdkManifest:
        """Creates the frameworks of an SDK folder from the libraries of its slices and writes its manifest with its shared files."""
        ordered = [slices[target.slice] for target in ApplePlatform.ALL if target.slice in slices]
        framework = folder / AppleSdkFiles.FRAMEWORK_NAME
        lua_framework = folder / AppleSdkFiles.LUA_NAME
        self.create_framework(framework, [(entry.library, include) for entry in ordered])
        self.create_framework(lua_framework, [(entry.lua, None) for entry in ordered])

        identifiers = ApplePort.identifiers(framework)
        lua_identifiers = ApplePort.identifiers(lua_framework)
        entries = []
        for entry in ordered:
            target = entry.target
            key = (target.xcframework_platform, target.xcframework_variant)
            # Each slice keeps the shader packages of 3D whose Metal libraries its kind of device loads.
            kept_shaders = folder / SdkSlice.SHADERS / target.slice
            Folders.remove(kept_shaders)
            shutil.copytree(entry.shaders, kept_shaders)
            texts = f"{SdkLicense.FOLDER.name}/{target.slice}"
            Folders.remove(folder / texts)
            licenses = ApplePort.copy_licenses(folder, texts, entry.licenses)
            libraries = {
                SdkSlice.ENGINE: f"{AppleSdkFiles.FRAMEWORK_NAME}/{identifiers[key]}/{AppleSdkFiles.LIBRARY_NAME}",
                SdkSlice.LUA: f"{AppleSdkFiles.LUA_NAME}/{lua_identifiers[key]}/{AppleSdkFiles.LUA_LIBRARY_NAME}",
            }
            files = {SdkSlice.SHADERS: f"{SdkSlice.SHADERS}/{target.slice}"}
            entries.append(SdkSlice.of(target.engine_target(), entry.architectures, libraries, files, licenses, SdkSlice.Linkage.STATIC))
        manifest = SdkManifest(
            folder=folder.resolve(),
            port=ApplePort.NAME,
            port_version=ApplePort.VERSION,
            engine_version=Repository.engine_version(),
            revision=revision,
            configuration=configuration,
            slices=tuple(entries),
            host_tools=(),
            files=MappingProxyType(shared),
        )
        manifest.save()
        return manifest

    @staticmethod
    def located(root: Path, licenses: tuple[SdkLicense, ...]) -> tuple[SdkLicense, ...]:
        """The licenses of a folder with the whole paths of their files."""
        return tuple(dataclasses.replace(entry, file=(root / entry.file).as_posix()) for entry in licenses)

    @staticmethod
    def copy_licenses(root: Path, folder: str, licenses: tuple[SdkLicense, ...]) -> tuple[SdkLicense, ...]:
        """Copies the texts of licenses, which name whole paths, into a folder of `root` and returns them with their files relative to `root`."""
        (root / folder).mkdir(parents=True, exist_ok=True)
        copied = []
        for entry in licenses:
            source = Path(entry.file)
            shutil.copy2(source, root / folder / source.name)
            copied.append(dataclasses.replace(entry, file=f"{folder}/{source.name}"))
        return tuple(copied)

    @staticmethod
    def architectures(target: XcodeTarget, requested: tuple[str, ...] | None) -> tuple[str, ...]:
        """The architectures of a slice that a request builds: the ones it names that the slice holds, or every architecture of the slice."""
        architectures = tuple(target.target.architectures)
        if not requested:
            return architectures
        chosen = tuple(architecture for architecture in architectures if architecture in requested)
        if not chosen:
            names = ", ".join(f'"{name}"' for name in architectures)
            raise UnsupportedTargetError(f'The slice "{target.slice}" builds {names}, and the request names none of them.')
        return chosen

    def build_architecture(self, target: XcodeTarget, architecture: str, configuration: str) -> Path:
        """Builds one architecture of a slice in its engine tree and installs its framework component into the folder `framework` of the tree, which it returns."""
        tree = EngineSdkTree(self.context, f"apple-{target.slice}-{architecture}-{configuration.lower()}")
        tree.tree.clear_for(None)
        if not tree.is_current():
            options = [*CMakeTree.generator(), "-DHAYLEN_BUILD_FRAMEWORK=ON", "-DHAYLEN_BUILD_PLAYER=OFF", "-DHAYLEN_BUILD_TOOLS=OFF", *AppleSdk.cmake_options(target.slice, architecture)]
            self.context.terminal.step(f'Configuring the engine of the slice "{target.slice}" on "{architecture}" in `{Repository.shown(tree.folder)}`')
            tree.tree.configure(tree.command(configuration, *options))
        self.context.terminal.step(f'Building the engine of the slice "{target.slice}" on "{architecture}"')
        tree.tree.build([ApplePort.BUILD], configuration)
        installed = tree.folder / "framework"
        Folders.remove(installed)
        tree.tree.install(ApplePort.FRAMEWORK_COMPONENT, installed, configuration)
        return installed

    def check_frameworks(self, target: XcodeTarget, library: Path, component: Path) -> None:
        """Checks that the merged library of a slice uses every system framework that the settings of the slice list for its platform."""
        settings = json.loads((component / "share" / "haylen" / AppleSdkFiles.SETTINGS_NAME).read_text(encoding="utf-8"))
        self.context.terminal.step(f'Checking the system frameworks of the slice "{target.slice}"')
        AppleFrameworkCheck(self.context).check(library, target.sdk, settings["frameworks"][target.frameworks])

    def check_symbols(self, target: XcodeTarget, library: Path) -> None:
        """Checks that the merged library of a slice keeps the symbols of OpenSSL and Poco hidden."""
        self.context.terminal.step(f'Checking the symbols that the slice "{target.slice}" exports')
        AppleSymbolCheck(self.context).check(library, target.sdk)

    def install_headers(self, tree: Path, configuration: str) -> Path:
        """Installs the SDK component of an engine tree beside it, whose headers, the same in every slice, go into the frameworks and the SDK folder."""
        installed = tree / "sdk"
        Folders.remove(installed)
        CMakeTree(self.context, tree).install(ApplePort.SDK_COMPONENT, installed, configuration)
        return installed

    def join(self, libraries: list[Path], output: Path) -> Path:
        """Joins the libraries of the architectures of a slice with `lipo`, or returns the one library of a slice of one architecture."""
        if len(libraries) == 1:
            return libraries[0]
        output.parent.mkdir(parents=True, exist_ok=True)
        self.context.process.run(["lipo", "-create", *libraries, "-output", output])
        return output

    def create_framework(self, framework: Path, libraries: list[tuple[Path, Path | None]]) -> None:
        Folders.remove(framework)
        command: list[object] = ["xcodebuild", "-create-xcframework"]
        for library, headers in libraries:
            command += ["-library", library, *(["-headers", headers] if headers is not None else [])]
        self.context.process.run([*command, "-output", framework])
        self.context.process.run(["codesign", "--sign", "-", "--timestamp=none", "--force", framework])
        self.context.process.run(["codesign", "--verify", "--strict", framework])

    @staticmethod
    def identifiers(framework: Path) -> dict[tuple[str, str | None], str]:
        """The identifier of every library of an xcframework by its platform and variant, such as `ios-arm64_x86_64-simulator`."""
        info = plistlib.loads((framework / "Info.plist").read_bytes())
        return {(entry["SupportedPlatform"], entry.get("SupportedPlatformVariant")): entry["LibraryIdentifier"] for entry in info["AvailableLibraries"]}

    @staticmethod
    def install_shared(folder: Path, installed: Path, component: Path) -> dict[str, str]:
        """Installs the files that every slice shares and returns them by their names: the headers from the SDK component of an engine tree, the CMake package of native libraries and the settings of Apple projects from its framework component, and the privacy manifest and the Swift helpers of the engine."""
        Folders.remove(folder / "include")
        shutil.copytree(installed / "include", folder / "include")
        Folders.remove(folder / "lib" / "cmake")
        shutil.copytree(component / "lib" / "cmake", folder / "lib" / "cmake")
        shutil.copy2(component / "share" / "haylen" / AppleSdkFiles.SETTINGS_NAME, folder / AppleSdkFiles.SETTINGS_NAME)
        shutil.copy2(Repository.ENGINE / "platform" / "apple" / AppleSdkFiles.PRIVACY_NAME, folder / AppleSdkFiles.PRIVACY_NAME)
        Folders.remove(folder / AppleSdkFiles.SWIFT_HELPERS_NAME)
        shutil.copytree(Repository.ENGINE / "platform" / "apple" / AppleSdkFiles.SWIFT_HELPERS_NAME, folder / AppleSdkFiles.SWIFT_HELPERS_NAME)
        return {
            AppleSdkFiles.FRAMEWORK: AppleSdkFiles.FRAMEWORK_NAME,
            AppleSdkFiles.LUA: AppleSdkFiles.LUA_NAME,
            AppleSdkFiles.SETTINGS: AppleSdkFiles.SETTINGS_NAME,
            AppleSdkFiles.PRIVACY: AppleSdkFiles.PRIVACY_NAME,
            AppleSdkFiles.SWIFT_HELPERS: AppleSdkFiles.SWIFT_HELPERS_NAME,
            AppleSdkFiles.INCLUDE: "include",
            AppleSdkFiles.CMAKE: "lib/cmake/haylen",
        }
