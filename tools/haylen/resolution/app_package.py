import dataclasses
from collections.abc import Iterable
from pathlib import Path

from haylen.core.environment_values import EnvironmentValues
from haylen.core.frozen import Frozen
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.contribution import Contribution
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.package_layout import PackageLayout
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_reference import PluginReference
from haylen.resolution.language_runtimes import LanguageRuntimes
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_resolver import PluginResolver
from haylen.resolution.plugin_source import PluginSource


class AppPackage:
    """The package of an app without a target, such as the package that a development server pushes, a zip or the shaders of an app compile from."""

    @staticmethod
    def read(context: ToolingContext, folder: Path, profile: str | None = None) -> PackageLayout:
        """Reads the layout of the package of an app from its `haylen.json`, with the folder of every plugin it lists or that the build profile that `profile` names lists, wherever the plugin comes from, the kind of its language runtime, whose sources lie in `source`, and the files that its plugins load at run time."""
        app = AppManifest.load(folder, profile, context.environment)
        source = PluginSource(app.folder, PluginLock.load(app.folder), context.process, context.terminal)
        loaded = PluginResolver(app, source).load(Configuration.DEBUG)
        app = PluginResolver.packaged(app, loaded)
        contributions = tuple(
            dataclasses.replace(contribution, fields=Frozen.freeze(manifest.values.fill(contribution.fields)))
            for reference, manifest in loaded
            for contribution in manifest.contributions
            if contribution.when is None or contribution.when.holds(AppPackage.values(reference, manifest))
        )
        runtimes = tuple(
            MergedContribution(contribution.type, contribution.fields, (contribution.owner,), (contribution.origin,), (contribution.folder,))
            for contribution in contributions
            if contribution.type == CoreContributions.LANGUAGE_RUNTIME
        )
        return PackageLayout.of_app(
            app, *PackageLayout.plugin_files(app, (manifest for _, manifest in loaded)), runtime=LanguageRuntimes.kind(app, runtimes), loaded=AppPackage.loaded_files(contributions)
        )

    @staticmethod
    def loaded_files(contributions: Iterable[Contribution | MergedContribution]) -> frozenset[str]:
        """The suffixes of the files of assets that the plugins of an app load at run time, which the package carries as they are."""
        return frozenset(suffix for contribution in contributions if contribution.type == CoreContributions.ASSET_FORMAT for suffix in contribution.fields["files"])

    @staticmethod
    def values(reference: PluginReference, manifest: PluginManifest) -> dict[str, object]:
        """The values of the parameters of a plugin that the conditions of its contributions read without a target: those that `haylen.json` gives and the defaults of the others, where a null value is no value."""
        defaults = {name: parameter.default for name, parameter in manifest.parameters.items() if parameter.has_default}
        given = {name: value for name, value in {**defaults, **reference.parameters}.items() if name not in manifest.secrets}
        return {name: value for name, value in given.items() if value is not None and not isinstance(value, EnvironmentValues.Pending)}
