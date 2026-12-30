import re
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path
from types import MappingProxyType

from haylen.cmake.cmake_app import CMakeApp
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.model.file_type import FileType
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.resolved_product import ResolvedProduct
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.project_files import ProjectFiles
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_links import DesktopLinks
from haylen.platforms.desktop.linux_categories import LinuxCategories
from haylen.platforms.desktop.linux_entries import LinuxEntries
from haylen.platforms.desktop.windows_resources import WindowsResources
from haylen.resolution.product_licenses import ProductLicenses
from haylen.resolution.system_libraries import SystemLibraries


@dataclass(frozen=True)
class DesktopProject:
    """The CMake project of a Windows or Linux app, which the backend generates whole from the template of its platform: the files of the template, the files that the section of the platform in `haylen.json` puts in their place, and the generated `app.cmake` with the values of the app, which finds the installed desktop SDK and builds the executable with `haylen_add_app` and the engine parts of the plugins, whose list `HaylenAppPlugins.cpp` holds, and the empty list of linked native libraries `HaylenAppNativeLibraries.cpp`, since a desktop app loads its native libraries at run time. Windows adds the values of its version resource and the script that offers to start the app at the end of the installer and registers the URL schemes and the types of files, and Linux completes its desktop entry and AppStream metainfo and writes the package of the MIME database with the types of files that the app owns. Lua and C++ apps share the project, and only the call of `haylen_add_app` differs."""

    TEMPLATE = Path(__file__).parent / "template"
    VALUES = "app.cmake"
    WINDOWS_MANIFEST = "resources/app.manifest"
    EXECUTION_LEVEL = re.compile(r'(<requestedExecutionLevel\b[^>]*\blevel=")([A-Za-z]+)(")')
    # The folders next to the executable of a Linux app, whose names an executable cannot take.
    LINUX_FOLDERS = frozenset({"app", "lib", ProductLicenses.FOLDER})

    product: ResolvedProduct
    content: Path
    native: Path
    plugin_files: Path
    bootstrap: bytes | None
    signed: bool
    icon: Mapping[str, bytes | None] = MappingProxyType({})

    @staticmethod
    def prebuilt_kind(platform: str) -> PrebuiltEnginePart.Kind:
        """The kind of the prebuilt engine parts that the apps of a platform link: a DLL beside the executable on Windows, whose format has no symbols that a static library can keep local, and a static library on Linux."""
        return PrebuiltEnginePart.Kind.SHARED if platform == "windows" else PrebuiltEnginePart.Kind.STATIC

    @staticmethod
    def template(platform: str) -> Path:
        return DesktopProject.TEMPLATE / platform

    @staticmethod
    def names(product: ResolvedProduct) -> tuple[str, ...]:
        """The names that the app itself takes in its folder, its executable and the folders next to it, which the executable of a Linux app cannot share."""
        app = DesktopApp.of_product(product)
        if product.platform == "windows":
            return f"{app.executable}.exe", "app", ProductLicenses.FOLDER
        if app.executable in DesktopProject.LINUX_FOLDERS:
            raise InvalidManifestError(
                f'The app folder `{Repository.shown(product.app.folder)}` gives the executable "{app.executable}", which is the name of a folder next to the executable of a Linux app. Name another executable in "platforms.linux.executableName", or rename the app folder.',
                origin=product.app.origin,
            )
        return app.executable, *DesktopProject.LINUX_FOLDERS

    def write(self, tree: GeneratedTree) -> list[str]:
        """Writes the project into a generated tree and returns the warnings of the files of the app that keep their own values."""
        platform = self.product.platform
        self.product.require_open_xr()
        app = DesktopApp.of_product(self.product)

        files = self.files(platform)
        schemes = DesktopLinks.schemes(self.product.primary)
        file_types = FileType.of(self.product.primary)
        warnings: list[str] = []
        if platform == "windows":
            files[WindowsResources.HEADER] = (WindowsResources.header(app, self.product.app.origin).encode(), None)
            files[DesktopProject.WINDOWS_MANIFEST] = (self.windows_manifest(app, self.text(files, DesktopProject.WINDOWS_MANIFEST)).encode(), None)
            files[DesktopLinks.SCRIPT] = (DesktopLinks.installer_script(app, schemes, file_types).encode(), None)
        else:
            entries = LinuxEntries()
            entry = entries.complete_entry(self.text(files, LinuxEntries.ENTRY), LinuxEntries.keys(app, schemes, DesktopLinks.mime_types(file_types)), self.shown(LinuxEntries.ENTRY))
            metainfo = entries.complete_metainfo(self.text(files, LinuxEntries.METAINFO), LinuxEntries.elements(app), self.shown(LinuxEntries.METAINFO))
            files[LinuxEntries.ENTRY] = (entry.encode(), None)
            files[LinuxEntries.METAINFO] = (metainfo.encode(), None)
            warnings += entries.warnings
            package = DesktopLinks.mime_package(file_types)
            if package is not None:
                files[DesktopLinks.MIME_PACKAGE] = (package.encode(), None)

        files[DesktopProject.VALUES] = (self.values(app, platform).encode(), None)
        files[EnginePartList.FILE] = (EnginePartList.source(self.product.primary.engine_parts, self.product.primary.built_in_plugins, self.product.app).encode(), None)
        files[LinkedLibraryList.FILE] = (LinkedLibraryList.source({}).encode(), None)
        if self.bootstrap is not None:
            files[ReleaseTool.BOOTSTRAP_FILE] = (self.bootstrap, ReleaseTool.BOOTSTRAP_MODE)
        for relative, (content, mode) in sorted(files.items()):
            tree.write_bytes(relative, content, mode)
        return warnings

    def files(self, platform: str) -> dict[str, tuple[bytes, int | None]]:
        """The files of the template of a platform, with the icon of the app and the files of the app that the key `files` of its section puts in their place or adds."""
        template = DesktopProject.template(platform)
        files = ProjectFiles.of(template, "")
        for path, content in self.icon.items():
            files.pop(path, None)
            if content is not None:
                files[path] = (content, None)
        section = self.product.primary.settings.get(platform, {})
        for destination, source in Frozen.thaw(section.get("files", {})).items():
            files |= ProjectFiles.of(self.product.app.folder / source, destination)
        return files

    def windows_manifest(self, app: DesktopApp, text: str) -> str:
        """The application manifest of a Windows app with the execution level of `platforms.windows.executionLevel`, which a manifest of the app that `files` gives keeps unless the key names another level, which stops with both owners."""
        found = DesktopProject.EXECUTION_LEVEL.search(text)
        if found is None:
            raise InvalidManifestError(
                f'The application manifest {self.shown(DesktopProject.WINDOWS_MANIFEST)} has no "requestedExecutionLevel", which sets the rights that the app asks Windows for. Keep the one of the template.',
                origin=self.product.app.origin,
            )
        own = DesktopProject.WINDOWS_MANIFEST in Frozen.thaw(self.product.primary.settings.get("windows", {}).get("files", {}))
        given = "executionLevel" not in self.product.primary.defaulted_settings.get("windows", frozenset())
        if own and not given:
            return text
        if own and found[2] != app.execution_level:
            raise InvalidManifestError(
                f'The application manifest {self.shown(DesktopProject.WINDOWS_MANIFEST)} asks for the level "{found[2]}", while "platforms.windows.executionLevel" of `{self.product.app.origin}` gives "{app.execution_level}". Remove the key, or make them agree.',
                origin=self.product.app.origin,
            )
        return DesktopProject.EXECUTION_LEVEL.sub(lambda match: f"{match[1]}{app.execution_level}{match[3]}", text, count=1)

    def shown(self, relative: str) -> str:
        section = self.product.primary.settings.get(self.product.platform, {})
        own = Frozen.thaw(section.get("files", {})).get(relative)
        return Repository.shown(self.product.app.folder / own) if own else f"the template {relative}"

    def text(self, files: dict[str, tuple[bytes, int | None]], relative: str) -> str:
        platform = self.product.platform
        if relative not in files:
            raise InvalidManifestError(
                f'The {platform.capitalize()} project has no "{relative}", which the tooling completes with the values of "haylen.json". Map it to a file of the app in the "files" of the section "{platform}", or leave it to the template.'
            )
        return files[relative][0].decode("utf-8")

    def values(self, app: DesktopApp, platform: str) -> str:
        """Writes `app.cmake`: the values of `haylen.json`, the content, the native libraries and the files of the plugins that the app ships, the executable that starts it, the installed SDK and the executable of the app with the engine parts of the plugins."""
        product = self.product
        values = {
            "HAYLEN_APP_NAME": app.name,
            "HAYLEN_APP_IDENTIFIER": app.identifier,
            "HAYLEN_APP_VERSION": app.version,
            "HAYLEN_APP_DESCRIPTION": app.description,
            "HAYLEN_APP_COMPANY": app.company,
            "HAYLEN_APP_COPYRIGHT": app.copyright,
            "HAYLEN_APP_WEBSITE": app.website,
            "HAYLEN_APP_EXECUTABLE": app.executable,
            "HAYLEN_APP_LAUNCHER": app.launcher,
            "HAYLEN_APP_CONTENT": self.content.as_posix(),
            "HAYLEN_APP_NATIVE": self.native.as_posix(),
            "HAYLEN_APP_FILES": self.plugin_files.as_posix(),
        }
        if platform == "linux":
            values["HAYLEN_APP_DEBIAN_SECTION"] = LinuxCategories.debian_section(app.category)
            packages = SystemLibraries.packages(product.primary)
            values["HAYLEN_APP_DEBIAN_RECOMMENDS"] = ", ".join(packages["Recommends"])
            values["HAYLEN_APP_DEBIAN_SUGGESTS"] = ", ".join(packages["Suggests"])
        if platform == "windows":
            values["CMAKE_MSVC_RUNTIME_LIBRARY"] = CMakeApp.msvc_runtime(product.request.engine_configuration)
            values["HAYLEN_APP_FILE_NAME"] = app.file_name
            values["HAYLEN_APP_SIGNED"] = "ON" if self.signed else "OFF"
            values["HAYLEN_APP_MINIMUM_SYSTEM"] = WindowsResources.check_minimum(product.primary.minimum_system_version)
        lines = [
            "# The values of haylen.json and the build of the executable of the app with the installed desktop SDK, which the tooling writes.",
            *(f"set({name} {CMakeApp.text(value)})" for name, value in values.items()),
            f"set(haylen_DIR {CMakeApp.text(product.primary.sdk.file('cmake').as_posix())})",
            "find_package(haylen CONFIG REQUIRED)",
        ]
        bootstrap = f'"${{CMAKE_CURRENT_LIST_DIR}}/{ReleaseTool.BOOTSTRAP_FILE}"' if self.bootstrap is not None else None
        lists = f'"${{CMAKE_CURRENT_LIST_DIR}}/{EnginePartList.FILE}" "${{CMAKE_CURRENT_LIST_DIR}}/{LinkedLibraryList.FILE}"'
        parts = {product.primary.target.architecture: product.primary.engine_parts}
        lines += CMakeApp.lines(product.app, "main", '"${HAYLEN_APP_CONTENT}"', bootstrap, lists, parts, kind=DesktopProject.prebuilt_kind(platform), console=app.console)
        return "\n".join([*lines, ""])
