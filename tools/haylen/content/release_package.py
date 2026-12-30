import dataclasses
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.app_manifest import AppManifest
from haylen.model.app_target import AppTarget
from haylen.model.configuration import Configuration
from haylen.model.merged_contribution import MergedContribution
from haylen.model.package_layout import PackageLayout
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.model.resolved_product import ResolvedProduct
from haylen.resolution.contribution_merger import ContributionMerger
from haylen.resolution.language_runtimes import LanguageRuntimes
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_resolver import PluginResolver
from haylen.resolution.plugin_source import PluginSource
from haylen.resolution.project_resolver import ProjectResolver


@dataclass(frozen=True)
class ReleasePackage:
    """The app and the package that a protected release is built from, with the plugins of the platform of a target, and what `haylen.json` says about its delivery: the server of its content updates and the named packs that stores deliver on their own, with the plugins and their merged contributions, whose tool extensions publish the release too. A backend and `content build` take it from the resolved product of a target, whose package carries the shader packages of 3D that the content tool writes from the SDK of the target, and `content publish`, which publishes only the content domain, resolves it without an SDK, since the content tool runs on the host. The release of a variant of the app, such as an App Clip, keeps part of the content under the name of the variant."""

    app: AppManifest
    package: PackageLayout
    plugins: tuple[ResolvedPlugin, ...] = ()
    contributions: tuple[MergedContribution, ...] = ()
    # The shader languages that the devices of the target read, which are all that the shader packages of its release carry, or none for a release that keeps every language.
    shader_languages: tuple[str, ...] = ()
    # The name of the variant of the app whose release this is, such as `clip`, or none for the release of the app.
    variant: str | None = None

    @staticmethod
    def of(product: ResolvedProduct) -> ReleasePackage:
        """The package of a resolved product. The shards of an app with a content server serve every kind of device of its platform, so such a release keeps every language of its shaders."""
        source = ReleasePackage(product.app, product.package, product.primary.plugins, product.primary.contributions)
        if source.content_server is not None:
            return source
        return dataclasses.replace(source, shader_languages=product.primary.sdk.slice.shader_languages)

    def of_variant(self, variant: str, kept: Sequence[str]) -> ReleasePackage:
        """The package of a variant of the app, which keeps the assets that `kept` names and builds its release under the name of the variant."""
        return dataclasses.replace(self, package=self.package.variant(self.app, kept), variant=variant)

    @staticmethod
    def resolve(app_folder: Path, target: AppTarget, context: ToolingContext, registry: BackendRegistry, profile: str | None = None) -> ReleasePackage:
        """Resolves the plugins of an app and of the build profile that `profile` names for the platform of a target in the Release configuration, which needs a pinned commit of every plugin of a repository."""
        app = AppManifest.load(app_folder, profile, context.environment)
        source = PluginSource(app.folder, PluginLock.load(app.folder), context.process, context.terminal)
        plugins = PluginResolver(app, source)
        platform = target.platform
        loaded = plugins.load(Configuration.RELEASE)
        app = PluginResolver.packaged(app, loaded)
        reads = registry.entry(target.name).description.plugin_parts
        types = ProjectResolver.contribution_types(registry, platform)
        resolved = plugins.for_platform(loaded, platform, types, reads)
        merged = ContributionMerger(types).merge(resolved.contributions)
        package = PackageLayout.of_app(app, *PackageLayout.plugin_files(app, (plugin.manifest for plugin in resolved.plugins)), runtime=LanguageRuntimes.kind(app, merged), platform=platform)
        return ReleasePackage(app, package, resolved.plugins, merged)

    @property
    def content_server(self) -> str | None:
        """The address of the server of content updates, which delivers the content that the app does not need to start."""
        updates = self.app.section("content").get("updates", {})
        return updates.get("baseUrl")

    @property
    def packs(self) -> tuple[str, ...]:
        """The named packs of the delivery rules, whose shards stores deliver apart from the app."""
        rules = self.app.section("content").get("delivery", ())
        return tuple(sorted({str(rule["pack"]) for rule in rules if "pack" in rule}))

    @property
    def splash_logo(self) -> str | None:
        """The package path of the splash logo, the one file of the package that platforms show on their own before the engine starts."""
        logo = self.app.section("splash").get("logo")
        return f"content/{logo}" if logo else None
