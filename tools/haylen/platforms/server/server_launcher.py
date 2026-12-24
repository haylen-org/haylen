from haylen.core.tooling_context import ToolingContext
from haylen.development.development_reach import DevelopmentReach
from haylen.development.running_app import RunningApp
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.server.server_project import ServerProject


class ServerLauncher:
    """Runs the installed server of an app on this machine, in development with the Debug configuration, where the development server pushes the saved files of the app and the server reloads them in place."""

    DEVICE = "This machine, as a dedicated server"
    PACKAGE = "app"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        executable = product.path / ServerProject.program(product.prepared.product)
        with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, product.path / ServerLauncher.PACKAGE) as run:
            run.show(ServerLauncher.DEVICE)
            run.follow([executable, *run.arguments, *launch.options.get(LaunchRequest.SERVER_OPTIONS, ()), *run.launch_arguments], cwd=product.path, environment=run.environment)
