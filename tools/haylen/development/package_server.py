import contextlib
import functools
from dataclasses import dataclass
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.content.package_assets import PackageAssets
from haylen.core.errors.development_error import DevelopmentError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.development.development_address import DevelopmentAddress
from haylen.development.development_reach import DevelopmentReach
from haylen.development.development_server import DevelopmentServer
from haylen.development.local_server import LocalServer
from haylen.development.package_handler import PackageHandler
from haylen.development.run_session import RunSession
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.launch_request import LaunchRequest
from haylen.model.product_folders import ProductFolders
from haylen.resolution.app_package import AppPackage


class PackageServer:
    """Serves the zip of the package of a Lua app and its development server on one port of the local network, both behind the token of the run, for a player on another device that downloads the package and plays it in development with the option `developmentServer` of `haylen.launch`. The manifest of the development server holds the files of the zip, so a player that downloaded it catches up on what changed since."""

    def __init__(self, context: ToolingContext, folder: Path, profile: str | None, host: str | None, port: int, content_tool: ContentTool, model_tool: ModelTool) -> None:
        self.context = context
        self.folder = folder
        self.profile = profile
        self.host = host
        self.port = port
        self.content_tool = content_tool
        self.model_tool = model_tool

    @dataclass(frozen=True)
    class Package:
        """The zipped package of an app, with the development server that knows its files."""

        app: AppManifest
        archive: Path
        development: DevelopmentServer

    def package(self) -> PackageServer.Package:
        """Zips the package of the app, before the server takes its port."""
        app = AppManifest.load(self.folder, self.profile, self.context.environment)
        if app.kind is AppKind.CPP:
            shown = Repository.shown(self.folder)
            raise DevelopmentError(f'The app `{shown}` is a C++ app, which has no package to serve. Run it with "haylen app run {shown}".')

        layout = AppPackage.read(self.context, app.folder, self.profile)
        PackageAssets(self.context, self.content_tool, self.model_tool).update(layout)
        archive = ProductFolders.app_folder(app.folder) / "served" / "app.zip"
        layout.zip(archive)
        development = DevelopmentServer(self.context, layout, DevelopmentServer.archive_manifest(archive), self.content_tool, self.model_tool)
        return PackageServer.Package(app, archive, development)

    def serve(self, package: PackageServer.Package) -> dict[str, str]:
        """Prints the address of the zip with the keys of the run, and serves until the key "q" or Ctrl+C stops it. It returns the address of the zip."""
        app, development = package.app, package.development
        address = DevelopmentAddress.of(DevelopmentReach.NETWORK, self.host)
        handler = functools.partial(PackageHandler, development=development, archive=package.archive, development_address=address.websocket(self.port, development.token))
        try:
            server = LocalServer((address.listen, self.port), handler)
        except OSError as error:
            raise DevelopmentError(f'The server cannot listen on port {self.port} of "{address.listen}": {error.strerror}. Stop what uses the port, or pick another one with "--port".') from error

        served = f"http://{LaunchRequest.authority(address.reached, self.port)}/haylen/{development.token}/app.zip"
        rows = [("App", f'{app.name} ("{app.identifier}")'), ("Address", f"`{served}`"), ("Hot reload", "Every file saved in the app reloads in the players that play it")]
        # The session follows no process, so it only gives the terminal back when it ends.
        session = RunSession(self.context, development)
        try:
            development.start(address.listen, self.port, None)
            session.show(rows, server.shutdown)
            with contextlib.suppress(KeyboardInterrupt):
                server.serve_forever()
        finally:
            session.end(failed=False)
            development.close()
            server.server_close()
        return {"url": served}
