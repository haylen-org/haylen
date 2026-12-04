import json
import plistlib
import shutil
from pathlib import Path
from types import MappingProxyType

from haylen.core.configuration import Configuration
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.native.cmake_tree import CMakeTree
from haylen.native.engine_sdk_tree import EngineSdkTree
from haylen.platforms.apple.apple_framework_check import AppleFrameworkCheck
from haylen.platforms.apple.apple_sdk_files import AppleSdkFiles
from haylen.platforms.apple.apple_symbol_check import AppleSymbolCheck
from haylen.platforms.apple.apple_target import AppleTarget
from haylen.platforms.apple.apple_targets import AppleTargets
from haylen.platforms.apple.xcode_tools import XcodeTools
from haylen.platforms.contract import Contract
from haylen.platforms.engine_port import EnginePort
from haylen.platforms.environment_report import EnvironmentReport
from haylen.platforms.port_capability import PortCapability
from haylen.platforms.port_description import PortDescription
from haylen.platforms.sdk_join_request import SdkJoinRequest
from haylen.platforms.sdk_request import SdkRequest
from haylen.sdk.sdk_folder import SdkFolder
from haylen.sdk.sdk_manifest import SdkManifest
from haylen.sdk.sdk_slice import SdkSlice
from haylen.toolchains.apple_sdk import AppleSdk


class AppleEnginePort(EnginePort):
    """The engine port of the Apple platforms, which builds the slices of the Apple SDK, one per system and environment: the engine and the runtime of every architecture of a slice merged in its `libhaylen.a` and the Lua layer with the Lua player in its `libhaylen-lua.a`, joined with `lipo` and gathered into `Haylen.xcframework` and `HaylenLua.xcframework`, both signed ad hoc so Xcode takes them as signed. The SDK folder keeps the slices that it holds of the same engine sources and configuration, so building one slice later adds it to the frameworks, and SDKs that hold different slices, such as SDKs that several machines built side by side, join into one. The SDK holds the headers, the CMake package of native libraries, the settings of Apple projects, the privacy manifest of the engine and the Swift helpers of the bridge."""

    NAME = "apple"
    VERSION = Repository.engine_version()
    TOOLS = ("xcodebuild", "cmake", "ninja", "haylen-shaderc")
    BUILD = "haylen-framework"
    FRAMEWORK_COMPONENT = "haylen-framework"
    SDK_COMPONENT = "haylen-sdk"

    def describe(self) -> PortDescription:
        targets = tuple(target.port_target() for target in AppleTargets.ALL)
        return PortDescription(AppleEnginePort.NAME, Contract.ENGINE_PORT, AppleEnginePort.VERSION, targets, AppleEnginePort.TOOLS, (), frozenset({PortCapability.JOIN}))

    def check_environment(self, target: str) -> EnvironmentReport:
        if Host.system() != "macos":
            return EnvironmentReport((), (f'The engine port "{AppleEnginePort.NAME}" builds the Apple SDK only on macOS, and this machine runs "{Host.system()}".',))
        apple = AppleTargets.of_slice(target)
        tools = [XcodeTools.xcode(), XcodeTools.sdk(apple.sdk, apple.xcode_platform), *XcodeTools.host_tools()]
        return EnvironmentReport(tuple(tools), ())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        targets = [AppleTargets.of_slice(name) for name in request.targets]
        folder = SdkFolder(request.folder, AppleEnginePort.NAME, AppleEnginePort.VERSION, request.revision, request.configuration)
        folder.begin()
        kept = folder.kept()
        configuration = request.configuration.value

        built: dict[str, tuple[AppleTarget, Path, Path, Path]] = {}
        component: Path | None = None
        for target in targets:
            architectures = AppleEnginePort.architectures(target, request.architectures)
            components = [self.build_architecture(target, architecture, configuration) for architecture in architectures]
            component = component or components[0]
            joined = Repository.ENGINE_BUILDS / f"apple-{target.slice}-{configuration.lower()}"
            library = self.join([path / "lib" / AppleSdkFiles.LIBRARY_NAME for path in components], joined / AppleSdkFiles.LIBRARY_NAME)
            self.check_frameworks(target, library, components[0])
            self.check_symbols(target, library)
            lua = self.join([path / "lib" / AppleSdkFiles.LUA_LIBRARY_NAME for path in components], joined / AppleSdkFiles.LUA_LIBRARY_NAME)
            built[target.slice] = (target, library, lua, components[0] / SdkSlice.SHADERS_FOLDER)
        if component is None:
            raise UnsupportedTargetError("The request names no slice of the Apple SDK to build.")
        installed = self.install_headers(component.parent, configuration)

        # The libraries of the slices that stay come out of the frameworks before they are made again.
        staging = request.folder.parent / f"{request.folder.name}.slices"
        Folders.remove(staging)
        slices: dict[str, tuple[AppleTarget, Path, Path, tuple[str, ...], Path]] = {}
        for entry in kept.slices if kept else ():
            target = AppleTargets.of_system(entry.system, entry.environment)
            if target.slice in built:
                continue
            copy = staging / target.slice
            copy.mkdir(parents=True)
            library = shutil.copy2(request.folder / entry.libraries[SdkSlice.ENGINE], copy / AppleSdkFiles.LIBRARY_NAME)
            lua = shutil.copy2(request.folder / entry.libraries[SdkSlice.LUA], copy / AppleSdkFiles.LUA_LIBRARY_NAME)
            shaders = Path(shutil.copytree(request.folder / entry.files[SdkSlice.SHADERS], copy / SdkSlice.SHADERS))
            slices[target.slice] = (target, Path(library), Path(lua), entry.architectures, shaders)
        for name, (target, library, lua, shaders) in built.items():
            slices[name] = (target, library, lua, AppleEnginePort.architectures(target, request.architectures), shaders)

        shared = AppleEnginePort.install_shared(request.folder, installed, component)
        manifest = self.create_sdk(request.folder, request.revision, request.configuration, slices, installed / "include", shared)
        Folders.remove(staging)
        return manifest

    def join_sdks(self, request: SdkJoinRequest) -> SdkManifest:
        """Gathers the slices of the SDKs into the frameworks of a new SDK, with the shared files of the first SDK, which every SDK of the same engine sources holds alike."""
        sources = {manifest.folder for manifest in request.manifests}
        if request.folder.resolve() in sources:
            raise InvalidOptionError(f"The joined SDK goes into `{Repository.shown(request.folder)}`, which holds one of the SDKs to join. Name another folder.")

        slices: dict[str, tuple[AppleTarget, Path, Path, tuple[str, ...], Path]] = {}
        for manifest in request.manifests:
            for entry in manifest.slices:
                target = AppleTargets.of_system(entry.system, entry.environment)
                if target.slice in slices:
                    raise UnsupportedTargetError(f'More than one of the SDKs to join holds the slice "{target.slice}". Join SDKs that hold different slices.')
                library = manifest.folder / entry.libraries[SdkSlice.ENGINE]
                lua = manifest.folder / entry.libraries[SdkSlice.LUA]
                slices[target.slice] = (target, library, lua, entry.architectures, manifest.folder / entry.files[SdkSlice.SHADERS])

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

    def create_sdk(
        self, folder: Path, revision: str, configuration: Configuration, slices: dict[str, tuple[AppleTarget, Path, Path, tuple[str, ...], Path]], include: Path, shared: dict[str, str]
    ) -> SdkManifest:
        """Creates the frameworks of an SDK folder from the libraries of its slices and writes its manifest with its shared files."""
        ordered = [slices[target.slice] for target in AppleTargets.ALL if target.slice in slices]
        framework = folder / AppleSdkFiles.FRAMEWORK_NAME
        lua_framework = folder / AppleSdkFiles.LUA_NAME
        self.create_framework(framework, [(library, include) for _, library, _, _, _ in ordered])
        self.create_framework(lua_framework, [(lua, None) for _, _, lua, _, _ in ordered])

        identifiers = AppleEnginePort.identifiers(framework)
        lua_identifiers = AppleEnginePort.identifiers(lua_framework)
        entries = []
        for target, _, _, architectures, shaders in ordered:
            key = (target.xcframework_platform, target.xcframework_variant)
            # Each slice keeps the shader packages of 3D whose Metal libraries its kind of device loads.
            kept_shaders = folder / SdkSlice.SHADERS / target.slice
            Folders.remove(kept_shaders)
            shutil.copytree(shaders, kept_shaders)
            libraries = {
                SdkSlice.ENGINE: f"{AppleSdkFiles.FRAMEWORK_NAME}/{identifiers[key]}/{AppleSdkFiles.LIBRARY_NAME}",
                SdkSlice.LUA: f"{AppleSdkFiles.LUA_NAME}/{lua_identifiers[key]}/{AppleSdkFiles.LUA_LIBRARY_NAME}",
            }
            entries.append(
                SdkSlice(
                    system=target.system,
                    environment=target.environment,
                    architectures=architectures,
                    abi=target.abi,
                    toolchain=AppleTarget.TOOLCHAIN,
                    runtime=AppleTarget.RUNTIME,
                    minimum_system_version=target.minimum_version,
                    graphics_apis=AppleTarget.GRAPHICS_APIS,
                    capabilities=target.capabilities,
                    libraries=MappingProxyType(libraries),
                    files=MappingProxyType({SdkSlice.SHADERS: f"{SdkSlice.SHADERS}/{target.slice}"}),
                )
            )
        manifest = SdkManifest(
            folder=folder.resolve(),
            port=AppleEnginePort.NAME,
            port_version=AppleEnginePort.VERSION,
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
    def architectures(target: AppleTarget, requested: tuple[str, ...] | None) -> tuple[str, ...]:
        """The architectures of a slice that a request builds: the ones it names that the slice holds, or every architecture of the slice."""
        if not requested:
            return target.architectures
        chosen = tuple(architecture for architecture in target.architectures if architecture in requested)
        if not chosen:
            names = ", ".join(f'"{name}"' for name in target.architectures)
            raise UnsupportedTargetError(f'The slice "{target.slice}" builds {names}, and the request names none of them.')
        return chosen

    def build_architecture(self, target: AppleTarget, architecture: str, configuration: str) -> Path:
        """Builds one architecture of a slice in its engine tree and installs its framework component into the folder `framework` of the tree, which it returns."""
        tree = EngineSdkTree(self.context, f"apple-{target.slice}-{architecture}-{configuration.lower()}")
        tree.tree.clear_for(None)
        if not tree.is_current():
            options = [*CMakeTree.generator(), "-DHAYLEN_BUILD_FRAMEWORK=ON", "-DHAYLEN_BUILD_PLAYER=OFF", "-DHAYLEN_BUILD_TOOLS=OFF", *AppleSdk.cmake_options(target.slice, architecture)]
            self.context.terminal.step(f'Configuring the engine of the slice "{target.slice}" on "{architecture}" in `{Repository.shown(tree.folder)}`')
            tree.tree.configure(tree.command(configuration, *options))
        self.context.terminal.step(f'Building the engine of the slice "{target.slice}" on "{architecture}"')
        tree.tree.build([AppleEnginePort.BUILD], configuration)
        installed = tree.folder / "framework"
        Folders.remove(installed)
        tree.tree.install(AppleEnginePort.FRAMEWORK_COMPONENT, installed, configuration)
        return installed

    def check_frameworks(self, target: AppleTarget, library: Path, component: Path) -> None:
        """Checks that the merged library of a slice uses every system framework that the settings of the slice list for its platform."""
        settings = json.loads((component / "share" / "haylen" / AppleSdkFiles.SETTINGS_NAME).read_text(encoding="utf-8"))
        self.context.terminal.step(f'Checking the system frameworks of the slice "{target.slice}"')
        AppleFrameworkCheck(self.context).check(library, target.sdk, settings["frameworks"][target.frameworks])

    def check_symbols(self, target: AppleTarget, library: Path) -> None:
        """Checks that the merged library of a slice keeps the symbols of OpenSSL and Poco hidden."""
        self.context.terminal.step(f'Checking the symbols that the slice "{target.slice}" exports')
        AppleSymbolCheck(self.context).check(library, target.sdk)

    def install_headers(self, tree: Path, configuration: str) -> Path:
        """Installs the SDK component of an engine tree beside it, whose headers, the same in every slice, go into the frameworks and the SDK folder."""
        installed = tree / "sdk"
        Folders.remove(installed)
        CMakeTree(self.context, tree).install(AppleEnginePort.SDK_COMPONENT, installed, configuration)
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
        shutil.copy2(Repository.ENGINE / "platform" / "apple" / AppleSdkFiles.SWIFT_HELPERS_NAME, folder / AppleSdkFiles.SWIFT_HELPERS_NAME)
        return {
            AppleSdkFiles.FRAMEWORK: AppleSdkFiles.FRAMEWORK_NAME,
            AppleSdkFiles.LUA: AppleSdkFiles.LUA_NAME,
            AppleSdkFiles.SETTINGS: AppleSdkFiles.SETTINGS_NAME,
            AppleSdkFiles.PRIVACY: AppleSdkFiles.PRIVACY_NAME,
            AppleSdkFiles.SWIFT_HELPERS: AppleSdkFiles.SWIFT_HELPERS_NAME,
            AppleSdkFiles.INCLUDE: "include",
            AppleSdkFiles.CMAKE: "lib/cmake/haylen",
        }
