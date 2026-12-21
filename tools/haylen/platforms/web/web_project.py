import html
import json
import re
import tempfile
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

from haylen.cmake.cmake_app import CMakeApp
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.model.configuration import Configuration
from haylen.model.plugin_list import PluginList
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.web_site_files import WebSiteFiles
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.project_files import ProjectFiles
from haylen.platforms.web.web_splash import WebSplash


@dataclass(frozen=True)
class WebProject:
    """The project of the site of an app, which the backend generates whole: the page files of the template at its root, with the files that the section `web` of `haylen.json` puts in their place, the page scripts of the app under `scripts/`, the web modules of the plugins under `plugins/<id>/` with `haylen-plugins.json`, which lists them in load order, the splash logo and `config.json` without the sizes of the downloads, which the build adds. Every build links a runtime of the app in the CMake project of `runtime/` with `haylen_add_app`, with the engine parts of the plugins and their list in `HaylenAppPlugins.cpp` and the empty list of the native libraries that it links in `HaylenAppNativeLibraries.cpp`, since a page links none. A Debug build hands the runtime the zipped package in `app.zip` and a release its protected release and its bootstrap."""

    TEMPLATE = Path(__file__).parent / "template"
    RUNTIME = "runtime"
    SCRIPTS = "scripts"
    PLUGINS = "plugins"
    PLACEHOLDER = "{{SCRIPTS}}"
    # The token of the language of the page in "index.html", which a page that "files" gives may leave out.
    LANGUAGE = "{{LANGUAGE}}"
    DEFAULT_LANGUAGE = "en"
    LOADER = "loader.js"
    # The splash of the engine, which the web SDK installs next to the runtime and the page loads before the loader.
    SPLASH_SCRIPT = "haylen-splash.js"

    product: ResolvedProduct
    content: Path | None
    bootstrap: bytes | None

    def language(self) -> str:
        """The language of the page, the fallback language of the `localization` of `haylen.json` in the form of BCP 47 that the engine reads it in, such as `pt-BR` for `pt_br`, which screen readers and the translation of browsers read, or English for an app without one."""
        given = str(self.product.app.section("localization").get("fallback", WebProject.DEFAULT_LANGUAGE))
        parts = [part for part in re.split(r"[-_]", given) if part]
        subtags = [parts[0].lower()] if parts else [WebProject.DEFAULT_LANGUAGE]
        for part in parts[1:]:
            if len(part) == 4 and part.isalpha():
                subtags.append(part.capitalize())
            elif len(part) == 2 and part.isalpha():
                subtags.append(part.upper())
            else:
                subtags.append(part.lower())
        return "-".join(subtags)

    def write(self, tree: GeneratedTree) -> None:
        files = ProjectFiles.of(WebProject.TEMPLATE, "")
        section = self.product.primary.settings.get("web", {})
        for destination, source in Frozen.thaw(section.get("files", {})).items():
            files |= ProjectFiles.of(self.product.app.folder / source, destination)

        scripts = [str(script) for script in section.get("scripts", ())]
        for script in scripts:
            files[f"{WebProject.SCRIPTS}/{script}"] = self.script(script)
        index = files.get("index.html")
        if index is None or WebProject.PLACEHOLDER.encode() not in index[0]:
            raise InvalidManifestError(
                f'The page "index.html" of the site has no "{WebProject.PLACEHOLDER}", where the tooling loads the loader and the page scripts. Keep it in the page that the "files" of "platforms.web" give.',
                origin=self.product.app.origin,
            )
        tags = "\n    ".join(f'<script src="{source}"></script>' for source in [WebProject.SPLASH_SCRIPT, WebProject.LOADER, *(f"{WebProject.SCRIPTS}/{script}" for script in scripts)])
        page = index[0].replace(WebProject.PLACEHOLDER.encode(), tags.encode()).replace(WebProject.LANGUAGE.encode(), html.escape(self.language()).encode())
        files["index.html"] = (page, index[1])

        splash = WebSplash.of(self.product)
        files[splash.file] = (splash.logo.read_bytes(), None)
        parts, modules = self.plugins()
        files |= modules
        files[PluginList.FILE] = (PluginList.encode(self.product.plugins, parts), None)
        config = {"name": self.product.app.name, "identifier": self.product.app.identifier, "transparent": splash.transparent, "splash": splash.describe()}
        files[WebSiteFiles.CONFIG] = ((json.dumps(config, indent=4) + "\n").encode(), None)

        files[f"{WebProject.RUNTIME}/CMakeLists.txt"] = (self.cmake().encode(), None)
        files[f"{WebProject.RUNTIME}/{EnginePartList.FILE}"] = (EnginePartList.source(self.product.primary.engine_parts).encode(), None)
        files[f"{WebProject.RUNTIME}/{LinkedLibraryList.FILE}"] = (LinkedLibraryList.source({}).encode(), None)
        if self.product.configuration is Configuration.DEBUG:
            files[WebSiteFiles.ARCHIVE] = (WebProject.archive(self.product), None)
        if self.bootstrap is not None:
            files[f"{WebProject.RUNTIME}/{ReleaseTool.BOOTSTRAP_FILE}"] = (self.bootstrap, ReleaseTool.BOOTSTRAP_MODE)
        for relative, (content, mode) in sorted(files.items()):
            tree.write_bytes(relative, content, mode)

    def script(self, script: str) -> tuple[bytes, int | None]:
        path = self.product.app.folder / script
        relative = PurePosixPath(script)
        if relative.is_absolute() or ".." in relative.parts or not path.is_file():
            raise InvalidManifestError(f'The script "{script}" of "platforms.web.scripts" in `{self.product.app.origin}` must be a file of the app folder.', origin=self.product.app.origin)
        return path.read_bytes(), None

    def plugins(self) -> tuple[dict[str, dict[str, object]], dict[str, tuple[bytes, int | None]]]:
        """Returns the web module of each plugin that has one, by its path in the site, and the files of the folder that holds each module, which go to `plugins/<id>/`."""
        parts: dict[str, dict[str, object]] = {}
        files: dict[str, tuple[bytes, int | None]] = {}
        for plugin in self.product.plugins:
            part = plugin.part(PluginPart.WEB)
            if part is None:
                continue
            path = plugin.folder / str(part.field("module"))
            if not path.is_file():
                raise InvalidManifestError(f'The web module `{Repository.shown(path)}` of the plugin "{plugin.id}" does not exist.', origin=plugin.manifest.origin)
            files |= ProjectFiles.of(path.parent, f"{WebProject.PLUGINS}/{plugin.id}")
            parts[plugin.id] = {"module": f"{WebProject.PLUGINS}/{plugin.id}/{path.name}"}
        return parts, files

    def cmake(self) -> str:
        """Writes the CMake project of the runtime of the page, the target `haylen` that `haylen_add_app` builds against the web SDK with the engine parts of the plugins."""
        sdk = self.product.primary.sdk.file("cmake")
        bootstrap = f'"${{CMAKE_CURRENT_LIST_DIR}}/{ReleaseTool.BOOTSTRAP_FILE}"' if self.bootstrap is not None else None
        lists = f'"${{CMAKE_CURRENT_LIST_DIR}}/{EnginePartList.FILE}" "${{CMAKE_CURRENT_LIST_DIR}}/{LinkedLibraryList.FILE}"'
        lines = [
            "# The runtime of the page of the app, which the tooling generates from haylen.json and builds against the web SDK with Emscripten.",
            "cmake_minimum_required(VERSION 3.28...4.4)",
            "project(App LANGUAGES C CXX)",
            "",
            f"set(haylen_DIR {CMakeApp.text(sdk.as_posix())})",
            "find_package(haylen CONFIG REQUIRED)",
            *CMakeApp.lines(self.product.app, "haylen", CMakeApp.text(self.content.as_posix()), bootstrap, lists, {self.product.primary.target.architecture: self.product.primary.engine_parts}),
        ]
        return "\n".join([*lines, ""])

    @staticmethod
    def archive(product: ResolvedProduct) -> bytes:
        """The zipped package that the page of a Debug build downloads, which the same files zip into the same bytes."""
        with tempfile.TemporaryDirectory() as folder:
            archive = Path(folder) / WebSiteFiles.ARCHIVE
            product.package.zip(archive)
            return archive.read_bytes()
