from haylen.core.tooling_context import ToolingContext
from haylen.development.site_run import SiteRun
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest


class WebLauncher:
    """Serves a built site with the headers of its policy, in development with the Debug configuration, where the development server pushes every saved file of the app to the open pages, and as it ships with the Release configuration."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        with SiteRun(self.context, product, launch, product.path) as run:
            run.serve()
