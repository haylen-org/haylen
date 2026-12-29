import html
import json
import re
from collections.abc import Mapping
from pathlib import Path

from haylen.content.release_entry import ReleaseEntry
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.plugin_list import PluginList
from haylen.model.plugin_part import PluginPart
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.model.web_site_files import WebSiteFiles
from haylen.native.machine_folders import MachineFolders
from haylen.native.symbol_resolution import SymbolResolution
from haylen.platforms.web.wasm_symbols import WasmSymbols
from haylen.platforms.web.web_addresses import WebAddresses
from haylen.platforms.web.web_platform import WebPlatform
from haylen.platforms.web.web_policy import WebPolicy
from haylen.platforms.web.web_project import WebProject
from haylen.platforms.web.web_runtime import WebRuntime
from haylen.platforms.web.web_site import WebSite


class WebVerifier:
    """Checks a built site: the page with its runtime, the policy that the page carries, every plugin with a web module in `haylen-plugins.json` with its module, the files of the start in the sizes that `config.json` names, and in the Release configuration the addresses that `WebAddresses` wrote and anything that a release never holds, such as Lua text, files of the package as they are, a zipped package or a key of the app, with the symbols of its runtime and the folders of the machine."""

    SOURCE = "web"
    COMMENT = re.compile(r"<!--.*?-->", re.DOTALL)
    POLICY = re.compile(r'<meta http-equiv="Content-Security-Policy" content="([^"]*)">')
    # What a policy covers only when it comes after it: scripts with the import map, styles, and the links that download a file.
    COVERED = re.compile(r"""<script\b|<style\b|<link\b[^>]*\brel=["']?(?:stylesheet|preload|modulepreload|prefetch)\b""", re.IGNORECASE)
    # The runtime of the page and the files that it loads from next to its script, which every site holds.
    SITE_FILES = ("index.html", WebProject.LOADER, WebSiteFiles.CONFIG, PluginList.FILE, *WebPlatform.PLAYER_FILES)

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def verify(self, product: BuildProduct) -> VerificationReport:
        site = product.path
        resolved = product.prepared.product
        failed = [f'The site lacks "{name}", which a page of the app loads.' for name in WebVerifier.SITE_FILES if not (site / name).is_file()]
        listed = {}
        if (site / PluginList.FILE).is_file():
            listed = {entry["id"]: entry for entry in json.loads((site / PluginList.FILE).read_text(encoding="utf-8"))["plugins"]}
        for plugin in resolved.plugins:
            entry = listed.get(plugin.id)
            if plugin.part(PluginPart.WEB) is not None and (entry is None or not (site / entry["module"]).is_file()):
                failed.append(f'The site lacks the web module of the plugin "{plugin.id}" that "haylen-plugins.json" lists. Prepare the app again.')

        if not failed:
            failed += WebVerifier.start_files(site)
            failed += WebVerifier.policy(site / "index.html")
            if resolved.configuration is Configuration.RELEASE:
                failed += WebAddresses(site).problems()

        checks = [VerificationCheck.failed("site", problem, WebVerifier.SOURCE) for problem in failed]
        if not checks:
            checks.append(VerificationCheck.passed("site", f"The site `{Repository.shown(site)}` holds the page, its runtime and the web modules of the plugins.", WebVerifier.SOURCE))
        if resolved.configuration is Configuration.RELEASE:
            checks += ReleaseTool.of(self.context, resolved).inspection(ReleasePackage.of(resolved), WebPlatform.RELEASE_PROFILE).checks(ReleaseEntry.of_folder(site), WebSite.RELEASE)
            checks += [
                VerificationCheck.failed("release", f'The site holds the zipped package "{path.relative_to(site).as_posix()}", while a release ships only its protected release.', WebVerifier.SOURCE)
                for path in sorted(site.rglob("*.zip"))
            ]
            checks += WebVerifier.symbols(product, self.context.environment)
        return VerificationReport(checks=tuple(checks))

    @staticmethod
    def policy(page: Path) -> list[str]:
        """The problems of the policy in the `<meta>` element of the page, which covers only what follows it, so it stands before the first script, style and download of the page, and which names the import map by its hash."""
        text = WebVerifier.COMMENT.sub("", page.read_text(encoding="utf-8"))
        found = WebVerifier.POLICY.search(text)
        if found is None:
            return ['The page "index.html" of the site carries no policy. Keep the mark "{{HEAD}}" in the page that the "files" of "platforms.web" give, and build the app again.']

        problems = []
        first = WebVerifier.COVERED.search(text)
        if first is not None and first.start() < found.start():
            problems.append(
                'The page "index.html" of the site loads a script, a style or a file before its policy, which covers only what follows it. Move the mark "{{HEAD}}" before them in the page that the "files" of "platforms.web" give, and build the app again.'
            )
        import_map = WebAddresses.IMPORT_MAP.search(text)
        if import_map is not None and WebPolicy.hash(import_map.group(2)) not in html.unescape(found.group(1)):
            problems.append('The policy of the page "index.html" of the site refuses its import map, whose hash it does not name, so no web module of a plugin loads. Build the app again.')
        return problems

    @staticmethod
    def start_files(site: Path) -> list[str]:
        """The problems of the files that `config.json` names for the start of the app: the splash logo and every download, each of which the site holds in the size that the bar of the splash counts with."""
        config = json.loads((site / WebSiteFiles.CONFIG).read_text(encoding="utf-8"))
        sizes = config["sizes"]
        names = (config["splash"]["logo"], *sizes)
        lacking = [f'The site lacks "{name}", which a page of the app loads.' for name in names if not (site / name).is_file()]
        return lacking + [
            f'The file "{name}" of the site changed after the build, which wrote another size for it. Build the app again.'
            for name, size in sizes.items()
            if (site / name).is_file() and (site / name).stat().st_size != size
        ]

    @staticmethod
    def symbols(product: BuildProduct, environment: Mapping[str, str]) -> list[VerificationCheck]:
        """Checks that the WebAssembly module of a release ships without its symbols, that the symbol map and the source map beside it resolve an address of the engine, and that the site and its symbols name no folder of this machine."""
        module = WasmSymbols(product.path / "haylen.wasm")
        checks = []
        unstripped = module.unstripped_sections()
        if unstripped:
            listed = ", ".join(f'"{name}"' for name in unstripped)
            checks.append(
                VerificationCheck.failed(
                    "stripped", f"The module `{Repository.shown(module.module)}` ships the sections {listed}, which only the symbols of the build hold. Build the app again.", WebVerifier.SOURCE
                )
            )
        folder = product.prepared.folders.symbols
        symbol_map, source_map = (folder / name for name in WebRuntime.SYMBOL_FILES)
        checks.append(SymbolResolution.verify(module.resolve(symbol_map, source_map), folder, WebVerifier.SOURCE))
        checks.append(WebVerifier.machine_folders(product, environment))
        return checks

    @staticmethod
    def machine_folders(product: BuildProduct, environment: Mapping[str, str]) -> VerificationCheck:
        """Checks that the page, its runtime, the web modules of the plugins and the symbols of a release name no folder of this machine. The release in `app/` holds only encrypted shards and signed manifests, so the check leaves it out."""
        code = [path for path in sorted(product.path.rglob("*")) if path.is_file() and path.relative_to(product.path).parts[0] != WebSite.RELEASE]
        shipped = [*(MachineFolders.Shipped.of_file(path) for path in code), *MachineFolders.Shipped.of_folder(product.prepared.folders.symbols)]
        folders = MachineFolders.of(product.prepared, environment)
        return MachineFolders.verify(shipped, folders, WebVerifier.SOURCE)
