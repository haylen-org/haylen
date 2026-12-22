from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.package_layout import PackageLayout
from haylen.resolution.language_runtimes import LanguageRuntimes
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_resolver import PluginResolver
from haylen.resolution.plugin_source import PluginSource


class AppPackage:
    """The package of an app without a target, such as the package that a development server pushes, a zip or the shaders of an app compile from."""

    @staticmethod
    def read(context: ToolingContext, folder: Path, profile: str | None = None) -> PackageLayout:
        """Reads the layout of the package of an app from its `haylen.json`, with the folder of every plugin it lists or that the build profile that `profile` names lists, wherever the plugin comes from, and the folder of the sources that the language runtime of its kind names."""
        app = AppManifest.load(folder, profile)
        source = PluginSource(app.folder, PluginLock.load(app.folder), context.process, context.terminal)
        loaded = PluginResolver(app, source).load(Configuration.DEBUG)
        runtimes = tuple(
            MergedContribution(contribution.type, contribution.fields, (contribution.owner,), (contribution.origin,), (contribution.folder,))
            for _, manifest in loaded
            for contribution in manifest.contributions
            if contribution.type == CoreContributions.LANGUAGE_RUNTIME
        )
        return PackageLayout.of_app(app, {manifest.id: manifest.folder for _, manifest in loaded}, languages=LanguageRuntimes.folders(app, runtimes))
