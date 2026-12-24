import shutil
from pathlib import Path
from typing import ClassVar

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.shader_stages import ShaderStages
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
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
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.android_sdk import AndroidSdk
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.gradle import Gradle
from haylen.toolchains.java import Java
from haylen.toolchains.shader_compiler import ShaderCompiler


class AndroidPort(EnginePort):
    """The engine port of Android, which builds the engine for every ABI it is asked for with the pinned NDK and installs an SDK of one slice per ABI: the CMake package that the native code of apps links against with the list of the system libraries that the engine links, and the parts that every ABI shares, the shader packages of 3D and the Android libraries of the engine in a local Maven repository. The ABIs build one after the other with every job, so the configures never write into the shared sources of the dependencies together and the compilers stay within the jobs. Several machines build the ABIs side by side as SDKs that join into one, of which one builds the shared parts for all."""

    NAME = "android"
    VERSION = Repository.engine_version()
    ABIS_FOLDER = "abis"
    MAVEN_FOLDER = "maven"
    # The folder that holds `haylen-shaders` with the shader packages of 3D, which are the same on every ABI.
    SHADERS_FOLDER = "shaders"
    # The option of the engine tree that builds the shader packages of 3D with the SDK.
    SHADERS_OPTION = "HAYLEN_SDK_SHADERS"
    # The system libraries that the engine lists for Android, which the engine tree writes from `HAYLEN_ANDROID_LIBRARIES` of `engine/cmake/haylen-app.cmake`.
    LIBRARIES_FILE = "haylen-android.json"
    # The libraries that the SDK of an ABI installs into its library folder, by their names.
    SDK_LIBRARIES: ClassVar[dict[str, str]] = {SdkSlice.ENGINE: "libhaylen.a", SdkSlice.RUNTIME: "libhaylen-runtime.a", SdkSlice.LUA: "libhaylen-lua.a", SdkSlice.PLAYER: "haylen-player.o"}

    def describe(self) -> PortDescription:
        tools = ("Android SDK", "Android NDK", "Android platform", "JDK", "Gradle", "cmake", "ninja")
        return PortDescription(
            name=AndroidPort.NAME,
            contract=Contract.ENGINE_PORT,
            version=AndroidPort.VERSION,
            targets=(AndroidPlatform.ENGINE,),
            tools=tools,
            host_tools=(),
            operations=frozenset({Operation.JOIN, Operation.SLICES_ONLY}),
        )

    def check_environment(self, target: str) -> EnvironmentReport:
        sdk = AndroidSdk(self.context.environment)
        tools = (
            sdk.status()[0],
            AndroidNdk(sdk).status(),
            sdk.platform_status(AndroidContributions.COMPILE_SDK, AndroidContributions.COMPILE_SDK_MINOR),
            Java(self.context.environment).status(),
            Gradle.status(),
            BuildTools.CMAKE.status(self.context.process),
            BuildTools.NINJA.status(self.context.process),
            ShaderCompiler.status(self.context),
        )
        return EnvironmentReport(tools=tools, problems=())

    def build_sdk(self, request: SdkRequest) -> SdkManifest:
        abis = request.architectures or AndroidNdk.ABIS
        unknown = [abi for abi in abis if abi not in AndroidPlatform.ABIS]
        if unknown:
            raise UnsupportedTargetError(f"The engine port of Android builds for {SchemaValidator.choices(list(AndroidNdk.ABIS))}, not for {SchemaValidator.choices(unknown, 'and')}.")

        kept = self.kept_slices(request)
        # The first ABI builds the parts that every ABI shares.
        sharing = None if request.slices_only else abis[0]
        trees = {abi: self.build_abi(request, abi, shaders=abi == sharing) for abi in abis}
        if sharing is not None:
            self.publish_libraries(request, trees[sharing])
        shared = sharing is not None or any(SdkSlice.SHADERS in entry.files for entry in kept)
        return AndroidPort.write_manifest(request.folder, request.revision, request.configuration, {entry.abi for entry in kept} | set(abis), shared)

    def join_sdks(self, request: SdkJoinRequest) -> SdkManifest:
        """Copies the ABIs of the SDKs into a new SDK, with the parts that every ABI shares from the first SDK that holds them, which every SDK of the same engine sources holds alike."""
        slices = request.slices(lambda entry: entry.abi)
        sharing = next((manifest for manifest in request.manifests if AndroidPlatform.MAVEN_FILE in manifest.files), None)
        if sharing is None:
            raise IncompatibleSdkError(
                'None of the SDKs to join holds the Android libraries and the shader packages of 3D, which every ABI shares. Build one of the SDKs again without "--slices-only".'
            )

        Folders.remove(request.folder)
        for abi, (manifest, _) in slices.items():
            shutil.copytree(manifest.folder / AndroidPort.ABIS_FOLDER / abi, request.folder / AndroidPort.ABIS_FOLDER / abi)
        for name in (AndroidPort.MAVEN_FOLDER, AndroidPort.SHADERS_FOLDER):
            shutil.copytree(sharing.folder / name, request.folder / name)
        return AndroidPort.write_manifest(request.folder, sharing.revision, sharing.configuration, set(slices), shared=True)

    @staticmethod
    def write_manifest(folder: Path, revision: str, configuration: Configuration, abis: set[str], shared: bool) -> SdkManifest:
        """Writes the manifest of the ABIs that an SDK folder holds, which names the parts that every ABI shares only when the folder holds them."""
        manifest = SdkManifest(
            folder=folder.resolve(),
            port=AndroidPort.NAME,
            port_version=AndroidPort.VERSION,
            engine_version=Repository.engine_version(),
            revision=revision,
            configuration=configuration,
            slices=tuple(AndroidPort.slice(folder, abi, shared) for abi in AndroidNdk.ABIS if abi in abis),
            host_tools=(),
            files={AndroidPlatform.MAVEN_FILE: AndroidPort.MAVEN_FOLDER} if shared else {},
        )
        manifest.save()
        return manifest

    def kept_slices(self, request: SdkRequest) -> tuple[SdkSlice, ...]:
        """Returns the slices of the SDK in the folder that were built from the same engine sources in the same configuration, which the new ABIs join. The files of an SDK of other sources or another configuration leave entirely."""
        existing = SdkManifest.usable(request.folder)
        if existing is not None and existing.port == AndroidPort.NAME and existing.revision == request.revision and existing.configuration is request.configuration:
            return existing.slices
        for name in (AndroidPort.ABIS_FOLDER, AndroidPort.MAVEN_FOLDER, AndroidPort.SHADERS_FOLDER, SdkManifest.FILE):
            path = request.folder / name
            if path.is_file():
                path.unlink()
            Folders.remove(path)
        return ()

    @staticmethod
    def slice(folder: Path, abi: str, shared: bool) -> SdkSlice:
        files = {
            AndroidPlatform.CMAKE_FILE: f"{AndroidPort.ABIS_FOLDER}/{abi}/lib/cmake/haylen",
            AndroidPlatform.LIBRARIES_FILE: f"{AndroidPort.ABIS_FOLDER}/{abi}/{AndroidPort.LIBRARIES_FILE}",
        }
        if shared:
            files[SdkSlice.SHADERS] = AndroidPort.SHADERS_FOLDER
        libraries = {name: f"{AndroidPort.ABIS_FOLDER}/{abi}/lib/{file}" for name, file in AndroidPort.SDK_LIBRARIES.items()}
        licenses = SdkLicense.installed(folder / AndroidPort.ABIS_FOLDER / abi, folder)
        return SdkSlice.of(AndroidPlatform.ENGINE, (abi,), libraries, files, licenses, SdkSlice.Linkage.STATIC)

    def build_abi(self, request: SdkRequest, abi: str, shaders: bool) -> CMakeTree:
        """Builds the SDK of one ABI in its tree under `build/engine` and installs it into the SDK folder with the list of the system libraries that the engine links, and with `shaders` the shader packages of 3D into the folder that every ABI shares."""
        configuration = request.configuration.value
        tree = CMakeTree(self.context, Repository.ENGINE_BUILDS / f"android-{abi}-{configuration.lower()}")
        compiler = ShaderCompiler.path(self.context)
        ndk = AndroidNdk(AndroidSdk(self.context.environment))
        tree.clear_for(None, ndk.toolchain)
        chosen = "ON" if shaders else "OFF"
        if not tree.configured or tree.cache_value("HAYLEN_SHADERC") != compiler.as_posix() or tree.cache_value(AndroidPort.SHADERS_OPTION) != chosen:
            self.context.terminal.step(f'Configuring the engine for "{abi}" in `{Repository.shown(tree.folder)}`')
            command: list[object] = ["cmake", "-S", Repository.ENGINE, "-B", tree.folder, "-G", "Ninja", f"-DCMAKE_BUILD_TYPE={configuration}", f"-DHAYLEN_SHADERC={compiler.as_posix()}"]
            command += [
                "-DHAYLEN_BUILD_PLAYER=ON",
                "-DHAYLEN_BUILD_SDK=ON",
                f"-D{AndroidPort.SHADERS_OPTION}={chosen}",
                "-DHAYLEN_BUILD_TESTS=OFF",
                "-DHAYLEN_BUILD_BENCHMARKS=OFF",
                "-DHAYLEN_BUILD_TOOLS=OFF",
                *ShaderStages.engine_options(tree),
            ]
            command += ndk.cmake_options(abi)
            tree.configure(command, env=self.context.environment)

        self.context.terminal.step(f'Building the engine for "{abi}" in the "{configuration}" configuration')
        tree.build(["haylen-sdk"], configuration)
        prefix = request.folder / AndroidPort.ABIS_FOLDER / abi
        Folders.remove(prefix)
        tree.install("haylen-sdk", prefix, configuration)
        shutil.copy2(tree.folder / AndroidPort.LIBRARIES_FILE, prefix / AndroidPort.LIBRARIES_FILE)
        if shaders:
            shared = request.folder / AndroidPort.SHADERS_FOLDER
            Folders.remove(shared)
            shutil.move(prefix / SdkSlice.SHADERS_FOLDER, shared)
        return tree

    def publish_libraries(self, request: SdkRequest, tree: CMakeTree) -> None:
        """Publishes the Android libraries of the engine to the Maven repository of the SDK, with the Kotlin transport of Varn from where CPM placed it for the native build."""
        varn = tree.cache_value("varn_SOURCE_DIR")
        if varn is None:
            raise BuildError(f"The configure step of the engine in `{Repository.shown(tree.folder)}` did not finish. Build the SDK again.")
        maven = request.folder / AndroidPort.MAVEN_FOLDER
        Folders.remove(maven)
        self.context.terminal.step("Publishing the Android libraries of the engine")
        builds = Repository.ENGINE_BUILDS / f"android-libraries-{request.configuration.value.lower()}"
        tasks = [f":{module}:publishReleasePublicationToArtifactsRepository" for module in AndroidPlatform.LIBRARIES]
        command: list[object] = [Gradle.path(self.context), "-p", Repository.ANDROID_LIBRARIES, *tasks, f"--max-workers={self.context.jobs}", "--project-cache-dir", builds / "gradle-cache"]
        command += [f"-PhaylenVarnSourceDir={varn}", f"-PhaylenMavenDir={maven}", f"-PhaylenBuildDirectory={builds}"]
        self.context.process.run(command, env=self.context.environment)
