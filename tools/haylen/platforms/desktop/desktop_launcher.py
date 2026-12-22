from typing import ClassVar

from haylen.core.tooling_context import ToolingContext
from haylen.development.development_reach import DevelopmentReach
from haylen.development.running_app import RunningApp
from haylen.model.build_product import BuildProduct
from haylen.model.file_type import FileType
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.desktop_links import DesktopLinks


class DesktopLauncher:
    """Runs an installed Windows or Linux app on this machine, in development with the Debug configuration, after it registers the links of the URL schemes and the types of files of the app for it."""

    DEVICES: ClassVar[dict[str, str]] = {"windows": "This PC", "linux": "This computer"}

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, product: BuildProduct, launch: LaunchRequest) -> None:
        resolved = product.prepared.product
        app = DesktopApp.of_product(resolved)
        layout = DesktopLayout.of(resolved.platform, app, product.path)
        links = DesktopLinks(self.context)
        schemes = DesktopLinks.schemes(resolved.primary)
        file_types = FileType.of(resolved.primary)
        if resolved.platform == "windows":
            links.register_windows(app, schemes, file_types, layout.executable)
        else:
            links.register_linux(app, schemes, file_types, layout.folder)
        with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, layout.folder / layout.package) as run:
            run.show(DesktopLauncher.DEVICES[resolved.platform])
            run.follow([layout.executable, *run.arguments, *run.launch_arguments], cwd=layout.executable.parent, environment=run.environment)
