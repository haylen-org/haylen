from haylen.content.protected_releases import ProtectedReleases
from haylen.content.release_package import ReleasePackage
from haylen.content.steam_depots import SteamDepots
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.package_request import PackageRequest
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_layout import DesktopLayout


class DesktopSteam:
    """The package format `steam`, which lays the installed Release build of an app out as the depot of its platform, and its named packs as depots of their own, with the build script of Steam."""

    FORMAT = "steam"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        options = SteamDepots.Options.parse(request.options)
        resolved = product.prepared.product
        source = ReleasePackage.of(resolved)
        release = ProtectedReleases.last(resolved.app, resolved.platform)
        layout = DesktopLayout.of(resolved.platform, DesktopApp.of_product(resolved), product.path)
        script = SteamDepots(self.context).stage(source, release, depot=resolved.platform, product=product.path, bundle=False, packs_place=layout.home, options=options, output=request.output)
        return (str(script),)
