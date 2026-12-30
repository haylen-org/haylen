import re
from dataclasses import dataclass
from pathlib import Path

from haylen.cmake.cmake_app import CMakeApp
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.model.app_manifest import AppManifest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.resolved_product import ResolvedProduct
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.project_files import ProjectFiles
from haylen.resolution.product_licenses import ProductLicenses


@dataclass(frozen=True)
class ServerProject:
    """The CMake project of the dedicated server of an app, which the backend generates whole from its template: the files of the template, the files that `platforms.server.files` of `haylen.json` puts in their place, the generated `app.cmake`, which finds the installed desktop SDK and builds the executable with `haylen_add_app` and `SERVER` with the engine parts of the plugins, and the `Dockerfile` of the container image with the executable of the server. Lua and C++ apps share the project, and only the call of `haylen_add_app` differs."""

    TEMPLATE = Path(__file__).parent / "template"
    SECTION = "server"
    VALUES = "app.cmake"
    DOCKERFILE = "Dockerfile"
    EXECUTABLE_TOKEN = "{{EXECUTABLE}}"
    # The folders next to the executable of a server, whose names it cannot take.
    FOLDERS = ("app", ProductLicenses.FOLDER)

    product: ResolvedProduct
    content: Path
    native: Path
    plugin_files: Path
    bootstrap: bytes | None

    @staticmethod
    def executable(product: ResolvedProduct) -> str:
        """The name of the executable of the server, the `executableName` of `platforms.server`, or else the name of the app folder in lowercase dash-case followed by `-server`."""
        named = product.primary.settings.get(ServerProject.SECTION, {}).get("executableName")
        if named:
            return str(named)
        slug = re.sub(r"[^a-z0-9]+", "-", product.app.folder.name.lower()).strip("-") or AppManifest.DEFAULT_SLUG
        return f"{slug}-server"

    @staticmethod
    def prebuilt_kind(platform: str) -> PrebuiltEnginePart.Kind:
        """The kind of the prebuilt engine parts that a server links: a DLL beside the executable on Windows, whose format has no symbols that a static library can keep local, and a static library elsewhere."""
        return PrebuiltEnginePart.Kind.SHARED if platform == "windows" else PrebuiltEnginePart.Kind.STATIC

    @staticmethod
    def program(product: ResolvedProduct) -> str:
        """The file of the executable of the server, with the suffix of Windows there."""
        executable = ServerProject.executable(product)
        return f"{executable}.exe" if product.platform == "windows" else executable

    @staticmethod
    def names(product: ResolvedProduct) -> tuple[str, ...]:
        """The names that the server itself takes in its folder, its executable and the folders next to it, which the executable cannot share."""
        executable = ServerProject.executable(product)
        if executable in ServerProject.FOLDERS:
            raise InvalidManifestError(
                f'The key "platforms.server.executableName" of `{product.app.origin}` gives the executable "{executable}", which is the name of a folder next to the executable of a server. Name another one.',
                origin=product.app.origin,
            )
        return ServerProject.program(product), *ServerProject.FOLDERS

    def write(self, tree: GeneratedTree) -> None:
        files = ProjectFiles.of(ServerProject.TEMPLATE, "")
        section = self.product.primary.settings.get(ServerProject.SECTION, {})
        for destination, source in Frozen.thaw(section.get("files", {})).items():
            files |= ProjectFiles.of(self.product.app.folder / source, destination)

        executable = ServerProject.executable(self.product)
        dockerfile, mode = files[ServerProject.DOCKERFILE]
        files[ServerProject.DOCKERFILE] = (dockerfile.decode("utf-8").replace(ServerProject.EXECUTABLE_TOKEN, executable).encode(), mode)
        files[ServerProject.VALUES] = (self.values(executable).encode(), None)
        files[EnginePartList.FILE] = (EnginePartList.source(self.product.primary.engine_parts, self.product.primary.built_in_plugins, self.product.app).encode(), None)
        files[LinkedLibraryList.FILE] = (LinkedLibraryList.source({}).encode(), None)
        if self.bootstrap is not None:
            files[ReleaseTool.BOOTSTRAP_FILE] = (self.bootstrap, ReleaseTool.BOOTSTRAP_MODE)
        for relative, (content, file_mode) in sorted(files.items()):
            tree.write_bytes(relative, content, file_mode)

    def values(self, executable: str) -> str:
        """Writes `app.cmake`: the executable, the content, the native libraries and the files of the plugins that the server ships, the installed SDK and the executable of the server with the engine parts of the plugins."""
        product = self.product
        values = {
            "HAYLEN_APP_EXECUTABLE": executable,
            "HAYLEN_APP_CONTENT": self.content.as_posix(),
            "HAYLEN_APP_NATIVE": self.native.as_posix(),
            "HAYLEN_APP_FILES": self.plugin_files.as_posix(),
        }
        if product.platform == "windows":
            values["CMAKE_MSVC_RUNTIME_LIBRARY"] = CMakeApp.msvc_runtime(product.request.engine_configuration)
        lines = [
            "# The values of haylen.json and the build of the executable of the server with the installed desktop SDK, which the tooling writes.",
            *(f"set({name} {CMakeApp.text(value)})" for name, value in values.items()),
            f"set(haylen_DIR {CMakeApp.text(product.primary.sdk.file('cmake').as_posix())})",
            "find_package(haylen CONFIG REQUIRED)",
        ]
        bootstrap = f'"${{CMAKE_CURRENT_LIST_DIR}}/{ReleaseTool.BOOTSTRAP_FILE}"' if self.bootstrap is not None else None
        lists = f'"${{CMAKE_CURRENT_LIST_DIR}}/{EnginePartList.FILE}" "${{CMAKE_CURRENT_LIST_DIR}}/{LinkedLibraryList.FILE}"'
        parts = {product.primary.target.architecture: product.primary.engine_parts}
        lines += CMakeApp.lines(product.app, "main", '"${HAYLEN_APP_CONTENT}"', bootstrap, lists, parts, kind=ServerProject.prebuilt_kind(product.platform), server=True)
        return "\n".join([*lines, ""])
