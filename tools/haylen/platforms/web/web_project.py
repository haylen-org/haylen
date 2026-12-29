import base64
import hashlib
import html
import json
import re
import tempfile
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from types import MappingProxyType

from haylen.cmake.cmake_app import CMakeApp
from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.model.configuration import Configuration
from haylen.model.file_type import FileType
from haylen.model.merged_contribution import MergedContribution
from haylen.model.plugin_list import PluginList
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.web_site_files import WebSiteFiles
from haylen.native.engine_part_list import EnginePartList
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.pipeline.project_files import ProjectFiles
from haylen.platforms.web.web_contributions import WebContributions
from haylen.platforms.web.web_icon import WebIcon
from haylen.platforms.web.web_platform import WebPlatform
from haylen.platforms.web.web_policy import WebPolicy
from haylen.platforms.web.web_splash import WebSplash
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.product_licenses import ProductLicenses


@dataclass(frozen=True)
class WebProject:
    """The project of the site of an app, which the backend generates whole: the page files of the template at its root, with the files that the section `web` of `haylen.json` puts in their place, the web modules of the plugins under `plugins/<id>/` with `haylen-plugins.json`, which lists them in load order with the scripts of their SDKs and the methods that need the activation of the person, the scripts of the plugin folders that the page and the service worker load under `plugin-scripts/<id>/`, the splash logo and `config.json` without the sizes of the downloads, which the build adds. The head of the page carries the Content Security Policy of the site and the import map of the web modules, `headers.json` names for the server the headers of what a page cannot carry, `manifest.webmanifest` joins the keys of the plugins and the app with those of `haylen.json`, the service worker `haylen-service-worker.js` imports the scripts that the plugins add to it, and `.well-known/` holds the files that associate the domain with the apps of the stores. Every build links a runtime of the app in the CMake project of `runtime/` with `haylen_add_app`, with the engine parts of the plugins and their list in `HaylenAppPlugins.cpp` and the empty list of the native libraries that it links in `HaylenAppNativeLibraries.cpp`, since a page links none. A Debug build hands the runtime the zipped package in `app.zip` and a release its protected release and its bootstrap."""

    TEMPLATE = Path(__file__).parent / "template"
    RUNTIME = "runtime"
    PLUGINS = "plugins"
    PLUGIN_SCRIPTS = "plugin-scripts"
    WELL_KNOWN = ".well-known"
    PLACEHOLDER = "{{SCRIPTS}}"
    # The icon of the page of an app without one, which the links to the icons of the app replace.
    EMPTY_ICON = b'<link rel="icon" href="data:,">'
    # The token in the head of "index.html" where the tooling puts the policy, the manifest and the import map of the page.
    HEAD = "{{HEAD}}"
    # A screen of a plugin opens a popup, which cross-origin isolation cuts off from the page that opened it, and a module adds its screens by name.
    SCREEN_CALL = "addScreen("
    # The keys of the web app manifest that `haylen.json` owns, which no plugin changes.
    MANIFEST_FIXED = ("name", "short_name", "lang")
    # The token of the language of the page in "index.html", which a page that "files" gives may leave out.
    LANGUAGE = "{{LANGUAGE}}"
    # The token of the name of the app in the title of "index.html", which search engines and the previews of links read without running the page, and which a page that "files" gives may leave out.
    NAME = "{{NAME}}"
    DEFAULT_LANGUAGE = "en"
    LOADER = "loader.js"
    # The splash of the engine, which the web SDK installs next to the runtime and the page loads before the loader.
    SPLASH_SCRIPT = "haylen-splash.js"
    # The feature of the Permissions-Policy that the immersive sessions of WebXR need, which a frame that holds the page must allow too.
    XR_FEATURE = "xr-spatial-tracking"

    product: ResolvedProduct
    content: Path | None
    bootstrap: bytes | None
    icon: Mapping[str, Path] = MappingProxyType({})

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

    def features(self) -> tuple[str, ...]:
        """The features of the Permissions-Policy that the engine uses for the app: the tracking of WebXR for an app whose `xr.modes` names immersive sessions."""
        return (WebProject.XR_FEATURE,) if self.product.app.section("xr").get("modes") else ()

    def write(self, tree: GeneratedTree) -> None:
        files = ProjectFiles.of(WebProject.TEMPLATE, "")
        files |= {name: (path.read_bytes(), None) for name, path in self.icon.items()}
        section = self.product.primary.settings.get("web", {})
        for destination, source in Frozen.thaw(section.get("files", {})).items():
            files |= ProjectFiles.of(self.product.app.folder / source, destination)

        parts, modules = self.plugins()
        files |= modules
        loaded = self.plugin_scripts(parts, files)
        workers = self.service_worker_scripts(files)
        self.check_editor_modules()

        import_map = WebProject.import_map(parts)
        policy = WebPolicy.of(self.product.primary.of_type(WebContributions.POLICY), loaded, () if import_map is None else (import_map,), self.features())
        self.check_isolation(policy)
        files["index.html"] = self.page(files, policy, import_map)
        files[WebSiteFiles.HEADERS] = ((json.dumps({"headers": policy.headers()}, indent=4) + "\n").encode(), None)
        files[WebSiteFiles.MANIFEST] = ((json.dumps(self.manifest(), indent=4) + "\n").encode(), None)
        for name, content in self.well_known_files().items():
            files[f"{WebProject.WELL_KNOWN}/{name}"] = ((json.dumps(content, indent=4) + "\n").encode(), None)

        splash = WebSplash.of(self.product)
        files[splash.file] = (splash.logo.read_bytes(), None)
        files[PluginList.FILE] = (PluginList.encode(self.product.plugins, parts), None)
        config = {"name": self.product.app.name, "identifier": self.product.app.identifier, "transparent": splash.transparent, "splash": splash.describe()}
        if self.product.app.app_groups:
            config["appGroups"] = list(self.product.app.app_groups)
        if workers:
            files[WebSiteFiles.SERVICE_WORKER] = (WebProject.service_worker(workers).encode(), None)
            config["serviceWorker"] = WebSiteFiles.SERVICE_WORKER
        files[WebSiteFiles.CONFIG] = ((json.dumps(config, indent=4) + "\n").encode(), None)

        files[f"{WebProject.RUNTIME}/CMakeLists.txt"] = (self.cmake().encode(), None)
        files[f"{WebProject.RUNTIME}/{EnginePartList.FILE}"] = (
            EnginePartList.source(self.product.primary.engine_parts, self.product.primary.built_in_plugins, self.product.app).encode(),
            None,
        )
        files[f"{WebProject.RUNTIME}/{LinkedLibraryList.FILE}"] = (LinkedLibraryList.source({}).encode(), None)
        if self.product.configuration is Configuration.DEBUG:
            files[WebSiteFiles.ARCHIVE] = (WebProject.archive(self.product), None)
        if self.bootstrap is not None:
            files[f"{WebProject.RUNTIME}/{ReleaseTool.BOOTSTRAP_FILE}"] = (self.bootstrap, ReleaseTool.BOOTSTRAP_MODE)
        files |= self.product_files(files)
        for relative, (content, mode) in sorted(files.items()):
            tree.write_bytes(relative, content, mode)

    def page(self, files: dict[str, tuple[bytes, int | None]], policy: WebPolicy, import_map: str | None) -> tuple[bytes, int | None]:
        """Writes `index.html` with the policy, the manifest and the import map in its head and the splash and the loader where the tooling loads them."""
        index = files.get("index.html")
        for placeholder, purpose in ((WebProject.HEAD, "the policy, the manifest and the import map"), (WebProject.PLACEHOLDER, "the splash and the loader")):
            if index is None or placeholder.encode() not in index[0]:
                raise InvalidManifestError(
                    f'The page "index.html" of the site has no "{placeholder}", where the tooling puts {purpose}. Keep it in the page that the "files" of "platforms.web" give.',
                    origin=self.product.app.origin,
                )

        head = [f'<meta http-equiv="Content-Security-Policy" content="{html.escape(policy.content_security_policy(header=False))}">', f'<link rel="manifest" href="{WebSiteFiles.MANIFEST}">']
        if self.icon:
            head += WebIcon.links()
        if import_map is not None:
            head.append(f'<script type="importmap">{import_map}</script>')
        tags = f'<script src="{WebProject.SPLASH_SCRIPT}"></script>\n    <script src="{WebProject.LOADER}" data-config="{WebSiteFiles.CONFIG}"></script>'
        page = index[0].replace(WebProject.HEAD.encode(), "\n    ".join(head).encode()).replace(WebProject.PLACEHOLDER.encode(), tags.encode())
        if self.icon:
            page = page.replace(WebProject.EMPTY_ICON, b"")
        named = page.replace(WebProject.NAME.encode(), html.escape(self.product.app.name).encode())
        return named.replace(WebProject.LANGUAGE.encode(), html.escape(self.language()).encode()), index[1]

    def check_isolation(self, policy: WebPolicy) -> None:
        """Stops a site that needs cross-origin isolation while plugins open screens, whose popups the isolation cuts off from the page."""
        if not policy.isolated:
            return
        screens = []
        for plugin in self.product.plugins:
            part = plugin.part(PluginPart.WEB)
            if part is None:
                continue
            folder = (plugin.folder / str(part.field("module"))).parent
            scripts = [path for path in folder.rglob("*") if path.suffix in (".js", ".mjs")]
            if any(WebProject.SCREEN_CALL in path.read_text(encoding="utf-8") for path in scripts):
                screens.append(f'"{plugin.id}"')
        if screens:
            owners = " and ".join(f'"{owner}"' for contribution in self.product.primary.of_type(WebContributions.POLICY) for owner in contribution.owners)
            raise InvalidContributionError(
                f'The policy of {owners} isolates the page across origins, which cuts it off from the popups of the screens that the plugins {", ".join(screens)} open. Leave out "crossOriginIsolated" or the plugins that open screens.'
            )

    @staticmethod
    def import_map(parts: dict[str, dict[str, object]]) -> str | None:
        """The import map of the page, which resolves `haylen-plugin:<id>` to the web module of each plugin, so the module of a plugin that depends on another shares one instance of it, or nothing for a site without web modules."""
        if not parts:
            return None
        imports = {f"haylen-plugin:{plugin}": f"./{part['module']}" for plugin, part in parts.items()}
        return json.dumps({"imports": imports}, separators=(",", ":"))

    @staticmethod
    def integrity(content: bytes) -> str:
        return "sha384-" + base64.b64encode(hashlib.sha384(content).digest()).decode("ascii")

    @staticmethod
    def plugin_path(contribution: MergedContribution, what: str) -> Path:
        """The file of the plugin folder that the `file` of a contribution names, which must exist."""
        relative = str(contribution.field("file"))
        path = contribution.folders[0] / relative
        if not path.is_file():
            raise InvalidContributionError(
                f'The {what} "{relative}" of the contribution "{contribution.type}" of the plugin "{contribution.owners[0]}" at `{contribution.origins[0]}` does not exist in the plugin folder.'
            )
        return path

    def plugin_file(self, contribution: MergedContribution, files: dict[str, tuple[bytes, int | None]]) -> tuple[str, bytes]:
        """Copies a script of the plugin folder that a contribution names to `plugin-scripts/<id>/`, which the release keeps as it is, so its hash holds, and returns its path in the site with its content."""
        relative = str(contribution.field("file"))
        content = WebProject.plugin_path(contribution, "script").read_bytes()
        site_path = f"{WebProject.PLUGIN_SCRIPTS}/{contribution.owners[0]}/{PurePosixPath(relative).as_posix()}"
        files[site_path] = (content, None)
        return site_path, content

    def plugin_scripts(self, parts: dict[str, dict[str, object]], files: dict[str, tuple[bytes, int | None]]) -> tuple[str, ...]:
        """Adds the scripts of the `web.script` contributions to the entries of their plugins in the list, each address with its hash, and returns the addresses of other servers, which the policy allows. Two plugins that name one address with different hashes stop the preparation."""
        hashes: dict[str, tuple[str, MergedContribution]] = {}
        for contribution in self.product.primary.of_type(WebContributions.SCRIPT):
            owner = contribution.owners[0]
            if owner not in parts:
                raise InvalidContributionError(
                    f'The plugin "{owner}" at `{contribution.origins[0]}` adds a script to the page through "{contribution.type}" but has no web part whose module uses it. Add a "web" part to its "parts".'
                )
            if contribution.field("file") is not None:
                source, content = self.plugin_file(contribution, files)
                integrity = WebProject.integrity(content)
            else:
                source = str(contribution.field("src"))
                integrity = str(contribution.field("integrity"))
                earlier = hashes.get(source)
                if earlier is not None and earlier[0] != integrity:
                    raise InvalidContributionError(
                        f'The script "{source}" has the hash "{earlier[0]}" for "{earlier[1].owners[0]}" at `{earlier[1].origins[0]}` and "{integrity}" for "{owner}" at `{contribution.origins[0]}`. Make them agree.'
                    )
                hashes[source] = (integrity, contribution)
            entry = parts[owner].setdefault("scripts", [])
            entry.append({"src": source, "integrity": integrity})
        return tuple(hashes)

    def check_editor_modules(self) -> None:
        """Checks that the module of every `web.editorModule` contribution exists in its plugin folder. The site leaves the modules out, since only a web editor starts them, through the request `plugins` of the editor contract."""
        for contribution in self.product.primary.of_type(WebContributions.EDITOR_MODULE):
            WebProject.plugin_path(contribution, "editor module")

    def service_worker_scripts(self, files: dict[str, tuple[bytes, int | None]]) -> tuple[str, ...]:
        """Copies the scripts of the `web.serviceWorker` contributions and returns their paths in the site, in the load order of their plugins."""
        return tuple(self.plugin_file(contribution, files)[0] for contribution in self.product.primary.of_type(WebContributions.SERVICE_WORKER))

    @staticmethod
    def service_worker(scripts: tuple[str, ...]) -> str:
        imported = ", ".join(json.dumps(script) for script in scripts)
        return f"// The one service worker of the site, which imports the scripts that the plugins of the app add to it.\nimportScripts({imported});\n"

    def manifest(self) -> dict[str, object]:
        """The web app manifest of the site: the name, the language, the icon and the background of `haylen.json`, a page that opens on its own as an app, the file handlers of the `fileType` contributions, which a browser that installed the site opens their files with, and the keys of the `web.manifest` contributions of the plugins and the app, which replace the others but never those that `haylen.json` and the file types own."""
        splash = WebSplash.of(self.product)
        manifest: dict[str, object] = {
            "name": self.product.app.name,
            "short_name": self.product.app.name,
            "lang": self.language(),
            "start_url": "./",
            "scope": "./",
            "display": "standalone",
            "background_color": splash.background,
        }
        if self.icon:
            manifest["icons"] = WebIcon.manifest()
        file_types = FileType.of(self.product.primary)
        fixed = WebProject.MANIFEST_FIXED
        if file_types:
            manifest["file_handlers"] = [
                {"action": "./", "accept": {mime_type: [f".{extension}" for extension in file_type.extensions] for mime_type in file_type.mime_types}} for file_type in file_types
            ]
            fixed = (*fixed, "file_handlers")
        for contribution in self.product.primary.of_type(WebContributions.MANIFEST):
            values = Frozen.thaw(contribution.fields["values"])
            for key in fixed:
                if key in values and values[key] != manifest[key]:
                    owners = " and ".join(f'"{owner}" at `{origin}`' for owner, origin in zip(contribution.owners, contribution.origins, strict=True))
                    raise InvalidContributionError(
                        f'The key "{key}" of the web app manifest comes from "haylen.json" or the file types of the plugins, and {owners} give it {json.dumps(values[key])}. Leave it out.'
                    )
            manifest |= values
        return manifest

    def well_known_files(self) -> dict[str, object]:
        """The files of `.well-known/` that the `web.wellKnownFile` contributions give, by their names."""
        found: dict[str, object] = {}
        for contribution in self.product.primary.of_type(WebContributions.WELL_KNOWN_FILE):
            found |= Frozen.thaw(contribution.fields["values"])
        return found

    def plugins(self) -> tuple[dict[str, dict[str, object]], dict[str, tuple[bytes, int | None]]]:
        """Returns the entry of the list of each plugin that has a web part, with its web module by its path in the site and the methods that need the activation of the person, and the files of the folder that holds each module, which go to `plugins/<id>/`."""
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
            activation = [str(method) for method in part.fields.get("userActivation", ())]
            if activation:
                parts[plugin.id]["userActivation"] = activation
        return parts, files

    def product_files(self, files: dict[str, tuple[bytes, int | None]]) -> dict[str, tuple[bytes, int | None]]:
        """The files that plugins put into the site and the notices of what the app ships, under `licenses/`, which never take a file that the site holds or the folder of the runtime."""
        placed: dict[str, tuple[bytes, int | None]] = {}
        primary = self.product.primary
        for item in ProductContributions.files(primary):
            if item.name in files or item.name in WebPlatform.PLAYER_FILES or item.name.split("/", 1)[0] in (WebProject.RUNTIME, ProductLicenses.FOLDER):
                owners = " and ".join(f'the plugin "{owner}"' for owner in item.owners)
                raise InvalidManifestError(f'The "productFile" "{item.name}" of {owners} takes a path that the site holds itself. Give it another destination.')
            placed[item.name] = (item.source.read_bytes(), None)
        return placed | {relative: (content, None) for relative, content in ProductLicenses.files(self.product).items()}

    def cmake(self) -> str:
        """Writes the CMake project of the runtime of the page, the target `haylen` that `haylen_add_app` builds against the web SDK with the engine parts and the libraries of the plugins."""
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
            *(f"target_link_libraries(haylen PRIVATE {CMakeApp.text(library.source.as_posix())})" for library in ProductContributions.libraries(self.product.primary)),
        ]
        return "\n".join([*lines, ""])

    @staticmethod
    def archive(product: ResolvedProduct) -> bytes:
        """The zipped package that the page of a Debug build downloads, which the same files zip into the same bytes."""
        with tempfile.TemporaryDirectory() as folder:
            archive = Path(folder) / WebSiteFiles.ARCHIVE
            product.package.zip(archive)
            return archive.read_bytes()
