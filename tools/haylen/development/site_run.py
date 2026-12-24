import webbrowser
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.core.errors.development_error import DevelopmentError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.development.development_address import DevelopmentAddress
from haylen.development.development_reach import DevelopmentReach
from haylen.development.development_server import DevelopmentServer
from haylen.development.run_session import RunSession
from haylen.development.site_server import SiteServer
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.pipeline.tool_assets import ToolAssets


class SiteRun:
    """The run of a built web site that the web backend serves from `PlatformBackend.run`. In development, the development server answers on the same port as the site, and the page connects to it, since the site server answers its `config.json` with the path and the token of the server, the development environment of the plugins and the build of the site, while the file of the site stays as the build wrote it. A page of an earlier build of the run, which stayed open while a native part of the app changed and the site built again, loads again with the new build. Its manifest holds the files of the `app.zip` of the site, so a page that loads late gets only what changed since. The server sends the headers of the policy that the site names in `headers.json`, and the option `open` opens the page in the default browser.

    ```python
    with SiteRun(self.context, product, launch, product.path) as run:
        run.serve()
    ```
    """

    CONFIG = "config.json"
    ARCHIVE = "app.zip"

    def __init__(self, context: ToolingContext, product: BuildProduct, launch: LaunchRequest, site: Path) -> None:
        self.context = context
        self.product = product
        self.launch = launch
        self.site = site
        self.development: DevelopmentServer | None = None
        self.server: SiteServer | None = None
        self.host = DevelopmentAddress.LOOPBACK
        self.session = RunSession(context)

    def __enter__(self) -> SiteRun:
        address = DevelopmentAddress.of(DevelopmentReach.LOOPBACK, self.launch.host)
        host = address.listen
        self.host = address.reached
        if not self.launch.development:
            self.server = SiteServer(self.site, host, self.launch.port)
            return self

        manifest = DevelopmentServer.archive_manifest(self.site / SiteRun.ARCHIVE)
        resolved = self.product.prepared.product
        environment = resolved.primary.development_environment()
        development = DevelopmentServer(
            self.context,
            resolved.package,
            manifest,
            ContentTool(self.context, resolved.content_tool),
            ModelTool(self.context, resolved.model_tool),
            resolved.primary.sdk,
            ToolAssets(self.context, resolved),
            environment,
        )
        server = SiteServer(self.site, host, self.launch.port, development=development)
        try:
            # Only an app that runs Lua has a debugger, of its Lua.
            development.start(host, server.port, self.launch.debugger_port if self.product.prepared.product.app.serves_debugger else None)
        except DevelopmentError:
            server.close()
            raise

        self.development = development
        self.server = server
        self.session = RunSession(self.context, development)
        if self.launch.follow_native is not None:
            self.launch.follow_native(self.session.quit, development.stopped)
        return self

    def __exit__(self, failure: type[BaseException] | None, *_: object) -> None:
        self.session.end(failure is not None)
        if self.development is not None:
            self.development.close()
        if self.server is not None:
            self.server.close()

    def rows(self) -> list[tuple[str, str]]:
        resolved = self.product.prepared.product
        rows = [("App", f'{resolved.app.name} ("{resolved.app.identifier}")'), ("Page", f"`{self.page}`"), ("Site", f"`{Repository.shown(self.site)}`")]
        if self.development is not None:
            rows.append(("Hot reload", "Every file saved in the app reloads in the open pages"))
        if self.development is not None and self.development.debugger is not None:
            rows.append(("Debugger", f"Attach an editor to port {self.development.debugger.port} of this machine, for log points, since a page cannot halt"))
        server = self.launch.server_address(self.host)
        if server is not None:
            rows.append(("Server", f'Plays beside the page, which reaches it at "{server}"'))
        return rows

    @property
    def page(self) -> str:
        """The address of the page of the site, with the launch arguments of the app in its `argument` parameters."""
        parameters = LaunchRequest.address_parameters(self.launch.arguments_at(self.host))
        return self.server.url + (f"?{'&'.join(parameters)}" if parameters else "")

    def serve(self) -> None:
        """Prints the summary of the site and the keys, opens the page when the launch asks for it, and serves until the key "q" or Ctrl+C stops the server."""
        self.session.show(self.rows(), self.server.shutdown)
        # A run that ended before its keys could stop it, such as one whose server failed, serves nothing.
        if self.session.quitting.is_set():
            return
        if self.launch.options.get(LaunchRequest.OPEN):
            webbrowser.open(self.page)
        self.server.serve()
