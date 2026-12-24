from collections.abc import Sequence
from pathlib import Path

from haylen.core.child import Child
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.pipeline.companion_server import CompanionServer
from haylen.pipeline.ui_test_folder import UiTestFolder
from haylen.sdk.host_tools import HostTools


class UiTestServer(CompanionServer):
    """The server that the UI tests of an app play against, such as the other side of a match: the app package of the folder `ui-tests/server` of the app, which the dedicated server of the SDK of this machine plays while the tests run, so a test reaches a program outside the device that it drives. An app without that folder has no server. The log and the user data of the server stay in the folder of the run in the build folder of the app."""

    TOOL = HostTools.Tool(name="haylen-server", title="dedicated server", purpose="which plays the server of the UI tests")
    FOLDER = "server"
    MANIFEST = "haylen.json"
    LOG = "server.log"
    DATA = "data"
    TITLE = "The server of the UI tests"
    BESIDE = "the tests"

    def __init__(self, context: ToolingContext, registry: BackendRegistry, app_folder: Path) -> None:
        super().__init__(context)
        self.registry = registry
        self.app_folder = app_folder
        self.package = app_folder / UiTestFolder.FOLDER / UiTestServer.FOLDER
        self.log: Path | None = None
        self.child: Child | None = None

    def start(self) -> None:
        """Starts the server of an app that has one."""
        if (self.package / UiTestServer.MANIFEST).is_file():
            self.play()

    def opening(self) -> str:
        return f"Starting the server of the UI tests in `{Repository.shown(self.package)}`"

    def begin(self, options: Sequence[str]) -> None:
        """Starts the program of the installed SDK of this machine, which holds it by the time the app is built, since the build takes its content tool from the same SDK."""
        program = HostTools.locate(self.context, self.registry, UiTestServer.TOOL)
        output = UiTestFolder.output(self.app_folder, UiTestServer.FOLDER)
        self.log = output / UiTestServer.LOG
        with self.log.open("wb") as sink:
            command = [program, self.package, "--data", output / UiTestServer.DATA, *options]
            self.child = self.context.process.spawn(command, env=self.context.environment, output=sink, session=True)

    def ended(self) -> str | None:
        status = self.child.poll()
        return f"with exit code {status}" if status is not None else None

    def end(self) -> None:
        self.child.stop(CompanionServer.STOP_SECONDS)

    def report(self) -> str:
        return f"Its log is in `{Repository.shown(self.log)}`."
