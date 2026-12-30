import gzip
import shutil
import statistics
import zipfile
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.served_site import ServedSite
from haylen.engine.web_checks import WebChecks
from haylen.model.configuration import Configuration
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.sdk_slice import SdkSlice
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.plugin_packaging import PluginPackaging
from haylen.sdk.sdk_catalog import SdkCatalog


class PluginLibraryCheck:
    """The check of the dynamic runtime of the web SDK, which a web editor plays and which loads the engine parts of plugins at run time: it packages the plugin of `engine/tests/data/web-plugin-library` for the web, whose side module the page `engine/tests/web/plugin-library-check.html` names, and a headless browser plays the app of the plugin in the dynamic runtime, on the page and in the Worker mode, where the editor contract also replaces the engine part between runs. It then measures the size and the start of that runtime next to the runtime of the web player, which links its plugins in."""

    APP = WebChecks.DATA / "web-plugin-library"
    PLUGIN = "loaded-part"
    PAGE = "plugin-library-check.html"
    # The archive that the page plays.
    PACKAGE = "package.zip"
    STEPS: ClassVar[list[str]] = [
        "answered through the engine part",
        "answered again after a restart",
        "let go of the engine part",
        "answered through the engine part of the editor",
        "answered through another version of the engine part",
    ]
    # The loads of the page of each runtime whose starts the check measures.
    LOADS = 5
    # The files of a runtime that a page of either downloads before its app starts.
    RUNTIME_FILES = ("haylen.js", "haylen.wasm")

    def __init__(self, context: ToolingContext, pipeline: AppPipeline) -> None:
        self.context = context
        self.registry = pipeline.registry
        self.checks = WebChecks(context, pipeline)

    def run(self, api: str | None) -> dict[str, object]:
        WebChecks.require_api(api)
        players = {SdkSlice.Linkage.DYNAMIC: self.player(), SdkSlice.Linkage.STATIC: self.checks.web_player()}
        folder = Repository.BUILD / "tests" / "web-plugin-library"
        Folders.remove(folder)
        packaged = folder / PluginLibraryCheck.PLUGIN
        binaries = PluginPackaging(self.context, self.registry).package(PluginLibraryCheck.APP / "plugins" / PluginLibraryCheck.PLUGIN, (WebChecks.TARGET,), None, packaged)

        sites = {linkage: folder / f"site-{linkage.value}" for linkage in players}
        for linkage, player in players.items():
            shutil.copytree(player, sites[linkage])
            shutil.copyfile(WebChecks.DRIVERS / PluginLibraryCheck.PAGE, sites[linkage] / "index.html")
            PluginLibraryCheck.write_package(sites[linkage] / PluginLibraryCheck.PACKAGE, packaged)
        site = sites[SdkSlice.Linkage.DYNAMIC]
        module = next(binaries.path(entry.file) for entry in binaries.slices if entry.kind is PrebuiltEnginePart.Kind.SHARED)
        shutil.copyfile(module, site / module.name)

        with ServedSite(site) as served:
            for hosting in ("page", "worker"):
                query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                place = " in the Worker mode" if hosting == "worker" else ""
                self.context.terminal.step(f"Running the plugin library check of the web{place} in a headless browser")
                report = self.checks.drive("plugin-library-check.mjs", (), "the plugin library check of the web", served.page(query))
                WebChecks.check_steps(report, PluginLibraryCheck.STEPS, f"The page of the plugin library check{place}")
        runtimes = {linkage.value: self.measure(sites[linkage], linkage, api) for linkage in sites}
        self.context.terminal.success("The page loaded the engine part of a plugin at run time and through the editor, which answered every app that lists it, on the page and in the Worker mode.")
        for linkage, measured in runtimes.items():
            self.context.terminal.info(f"The {linkage} runtime takes {measured['bytes']} bytes, {measured['compressedBytes']} compressed, and starts the app after {measured['startMilliseconds']} ms.")
        return {"site": str(site), "graphicsApi": api, "runtimes": runtimes}

    def measure(self, site: Path, linkage: SdkSlice.Linkage, api: str | None) -> dict[str, object]:
        """The size of the runtime of a site, as it is and compressed with gzip as a server sends it, and the median of the milliseconds from the start of its page to the start of an app without engine parts of plugins."""
        self.context.terminal.step(f"Measuring the start of the {linkage.value} runtime in a headless browser")
        with ServedSite(site) as served:
            report = self.checks.drive("plugin-library-check.mjs", (), "the measure of the start of a web runtime", served.page(WebChecks.query(api, "plugins=none")), str(PluginLibraryCheck.LOADS))
        WebChecks.check_steps(report, ["started the app"] * PluginLibraryCheck.LOADS, f"The page of the {linkage.value} runtime")
        contents = [(site / name).read_bytes() for name in PluginLibraryCheck.RUNTIME_FILES]
        return {
            "bytes": sum(len(content) for content in contents),
            "compressedBytes": sum(len(gzip.compress(content)) for content in contents),
            "startMilliseconds": round(statistics.median(report["starts"])),
        }

    def player(self) -> Path:
        """The player of the dynamic runtime in the web SDK of the current engine sources, which only `haylen sdk build` with `--dynamic-runtime` builds."""
        revision = self.context.engine_revision.read()
        for manifest in SdkCatalog(self.context.environment).manifests():
            if manifest.configuration is not Configuration.RELEASE or manifest.revision != revision:
                continue
            for candidate in manifest.slices:
                if candidate.linkage is SdkSlice.Linkage.DYNAMIC and "player" in candidate.files:
                    return manifest.path(candidate.files["player"])
        raise BuildError(
            'No installed web SDK holds the dynamic runtime of these engine sources. Build it with "haylen sdk build --target web --dynamic-runtime" after "haylen sdk build --target web".'
        )

    @staticmethod
    def write_package(archive: Path, plugin: Path) -> None:
        """Writes the zipped package of the app with the Lua API of the packaged plugin, as the package of an app holds it."""
        app = PluginLibraryCheck.APP
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as package:
            package.write(app / "haylen.json", "haylen.json")
            for root, base in ((app / "source", "source"), (plugin / "source", f"plugins/{PluginLibraryCheck.PLUGIN}/source")):
                for file in sorted(path for path in root.rglob("*") if path.is_file()):
                    package.write(file, f"{base}/{file.relative_to(root).as_posix()}")
            package.write(plugin / "plugin.json", f"plugins/{PluginLibraryCheck.PLUGIN}/plugin.json")
