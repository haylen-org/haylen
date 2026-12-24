from dataclasses import dataclass
from pathlib import Path

from haylen.cmake.cmake_app import CMakeApp
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.native_library import NativeLibrary
from haylen.model.resolved_product import ResolvedProduct
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.native.prefix_maps import PrefixMaps
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.platforms.android.android_template import AndroidTemplate


@dataclass(frozen=True)
class AndroidNativeBuild:
    """The native code of an Android app, which the external native build of Gradle compiles for every ABI of the product against the engine SDK of that ABI: the library `haylen-app` that the activity loads, with the sources of a C++ app or the Lua player of the SDK, the engine parts of the plugins and the list of them that the engine reads, the empty list of the native libraries that it links statically, since Android loads them at run time, and with the bootstrap in a release, and the native libraries of the app and its plugins that build from a CMake project. Prebuilt libraries go into `jniLibs` as they are."""

    APP_LIBRARY = "haylen-app"
    FOLDER = "native"
    CMAKE_LISTS = f"{FOLDER}/CMakeLists.txt"
    BOOTSTRAP = f"{FOLDER}/{ReleaseTool.BOOTSTRAP_FILE}"
    PLUGINS = f"{FOLDER}/{EnginePartList.FILE}"
    LINKED_LIBRARIES = f"{FOLDER}/{LinkedLibraryList.FILE}"
    PACKAGE = "app/src/main/assets/app"

    product: ResolvedProduct
    built: tuple[NativeLibrary, ...]
    prebuilt: tuple[NativeLibrary, ...]

    @staticmethod
    def of(product: ResolvedProduct) -> AndroidNativeBuild:
        libraries = product.primary.native_libraries
        built = tuple(library for library in libraries if library.cmake is not None)
        prebuilt = tuple(library for library in libraries if library.cmake is None)
        return AndroidNativeBuild(product, built, prebuilt)

    @property
    def targets(self) -> tuple[str, ...]:
        """The CMake targets of the external native build."""
        return (AndroidNativeBuild.APP_LIBRARY, *(library.name for library in self.built))

    @property
    def abis(self) -> tuple[str, ...]:
        return tuple(project.target.abi for project in self.product.projects)

    def cmake_lists(self, release: bool, maps: PrefixMaps) -> str:
        """The CMake project of the native code, which picks the SDK of each ABI by the ABI that Gradle builds and maps the folders of the machine in every compile of the app and of its native libraries."""
        lines = [f"set({CMakeApp.text('HAYLEN_SDK_' + project.target.abi)} {CMakeApp.text(project.sdk.file(AndroidPlatform.CMAKE_FILE).as_posix())})" for project in self.product.projects]
        tokens = {"PREFIX_MAPS": maps.cmake(toolchain=True), "SDKS": "\n".join(lines), "APP": self.app_lines(release), "LIBRARIES": self.library_lines()}
        return AndroidTemplate.render(AndroidTemplate.NATIVE, tokens)

    def app_lines(self, release: bool) -> str:
        # The package of the generated project is what the app ships, which Gradle takes into the assets itself.
        content = f'"${{CMAKE_CURRENT_LIST_DIR}}/../{AndroidNativeBuild.PACKAGE}"'
        bootstrap = f'"${{CMAKE_CURRENT_LIST_DIR}}/{ReleaseTool.BOOTSTRAP_FILE}"' if release else None
        lists = f'"${{CMAKE_CURRENT_LIST_DIR}}/{EnginePartList.FILE}" "${{CMAKE_CURRENT_LIST_DIR}}/{LinkedLibraryList.FILE}"'
        parts = {project.target.abi: project.engine_parts for project in self.product.projects}
        lines = CMakeApp.lines(self.product.app, AndroidNativeBuild.APP_LIBRARY, content, bootstrap, lists, parts, architecture="${ANDROID_ABI}")
        return "\n".join(["", *lines]) + "\n"

    def library_lines(self) -> str:
        """Adds the CMake project of every library once, whose target of the name of the library builds as a shared library."""
        if not self.built:
            return ""
        lines = ["", "set(BUILD_SHARED_LIBS ON)"]
        folders: list[Path] = []
        for library in self.built:
            if library.cmake in folders:
                continue
            folders.append(library.cmake)
            lines.append(f"add_subdirectory({CMakeApp.text(library.cmake.as_posix())} {CMakeApp.text('libraries/' + library.name)} EXCLUDE_FROM_ALL)")
        return "\n".join(lines) + "\n"

    def prebuilt_files(self) -> dict[str, Path]:
        """The prebuilt libraries in the `jniLibs` of the app module, from their folders of one subfolder per ABI, for the ABIs of the product. The folders of two libraries may carry the same dependency, such as `libc++_shared.so`, and fail when they carry two different ones, since the app holds one file of each name."""
        files: dict[str, Path] = {}
        for library in self.prebuilt:
            folder = library.files[AndroidPlatform.PLATFORM]
            for abi in self.abis:
                built = folder / abi / f"lib{library.name}.so"
                if not built.is_file():
                    raise InvalidManifestError(
                        f'The native library "{library.name}" has no `{Repository.shown(built)}`. Its Android files are a folder with one subfolder of libraries per ABI, and the app builds for "{abi}".',
                        origin=self.product.app.origin,
                    )
                for path in sorted((folder / abi).glob("*.so")):
                    placed = files.setdefault(f"app/src/main/jniLibs/{abi}/{path.name}", path)
                    if placed != path and placed.read_bytes() != path.read_bytes():
                        raise InvalidManifestError(
                            f'The native libraries of the app bring two different files "{path.name}" for "{abi}", `{Repository.shown(placed)}` and `{Repository.shown(path)}`, and an Android app holds one library of each name. Ship the same file in both folders.',
                            origin=self.product.app.origin,
                        )
        return files
