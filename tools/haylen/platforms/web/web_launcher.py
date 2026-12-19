from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.tooling_context import ToolingContext
from haylen.development.site_run import SiteRun
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.web.web_site import WebSite


class WebLauncher:
    """Serves a built site, in development with the Debug configuration, where the development server pushes every saved file of the app to the open pages, and as it ships with the Release configuration."""

    # A screen of a plugin opens a popup, which the opener policy `same-origin` cuts off from the page that opened it, and a module registers its screens by name.
    SCREEN_CALL = "registerScreen("
    ISOLATING_OPENER = "same-origin"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        screens = WebLauncher.screen_plugins(product.prepared.product)
        if launch.options.get(LaunchRequest.COOP) == WebLauncher.ISOLATING_OPENER and screens:
            names = ", ".join(f'"{plugin}"' for plugin in screens)
            raise InvalidOptionError(
                f'The plugins {names} open screens, whose popups the header "Cross-Origin-Opener-Policy: same-origin" cuts off from the app. Serve the page with "--coop same-origin-allow-popups" or "--coop off".'
            )
        with SiteRun(self.context, product, launch, product.path) as run:
            run.serve()

    @staticmethod
    def screen_plugins(product: ResolvedProduct) -> list[str]:
        """The plugins whose web modules open screens."""
        found = []
        for plugin in product.plugins:
            part = plugin.part(PluginPart.WEB)
            if part is None:
                continue
            folder = (plugin.folder / str(part.field("module"))).parent
            scripts = [path for path in folder.rglob("*") if path.suffix in WebSite.MODULE_SUFFIXES]
            if any(WebLauncher.SCREEN_CALL in path.read_text(encoding="utf-8") for path in scripts):
                found.append(plugin.id)
        return found
