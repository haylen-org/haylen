from pathlib import Path

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.pipeline.ui_test_folder import UiTestFolder
from haylen.sdk.host_tools import HostTools


class UiTestServer:
    """The server that the UI tests of an app play against, such as the other side of a match: the app package of the folder `ui-tests/server` of the app, which the dedicated server of the SDK of this machine plays while the tests run, so a test reaches a program outside the device that it drives. An app without that folder has no server. The log and the user data of the server stay in the folder of the run in the build folder of the app."""

    TOOL = HostTools.Tool(name="haylen-server", title="dedicated server", purpose="which plays the server of the UI tests")
    FOLDER = "server"
    MANIFEST = "haylen.json"
    LOG = "server.log"
    DATA = "data"
    # The bound of the end of the server, longer than the seconds that the server gives its app to quit.
    STOP_SECONDS = 15

    def __init__(self, context: ToolingContext, registry: BackendRegistry, app_folder: Path) -> None:
        self.context = context
        self.registry = registry
        self.app_folder = app_folder
        self.package = app_folder / UiTestFolder.FOLDER / UiTestServer.FOLDER
        self.log: Path | None = None
        self.child: Child | None = None

    def __enter__(self) -> UiTestServer:
        return self

    def __exit__(self, kind: type[BaseException] | None, error: BaseException | None, trace: object) -> None:
        """Ends the server. A server that ended before the tests did fails a run that passed, and only warns after a run that failed, whose own failure the developer reads first."""
        if self.child is None or self.log is None:
            return
        status = self.child.poll()
        if status is None:
            self.child.stop(UiTestServer.STOP_SECONDS)
            return

        message = f"The server of the UI tests ended with exit code {status} before the tests did. Its log is in `{Repository.shown(self.log)}`."
        if kind is None:
            raise BuildError(message)
        self.context.terminal.warning(message)

    def start(self) -> None:
        """Starts the server of an app that has one. The installed SDK of this machine holds the program by the time the app is built, since the build takes its content tool from the same SDK."""
        if not (self.package / UiTestServer.MANIFEST).is_file():
            return
        program = HostTools.locate(self.context, self.registry, UiTestServer.TOOL)
        output = UiTestFolder.output(self.app_folder, UiTestServer.FOLDER)
        self.log = output / UiTestServer.LOG
        self.context.terminal.step(f"Starting the server of the UI tests in `{Repository.shown(self.package)}`")
        with self.log.open("wb") as sink:
            self.child = self.context.process.spawn([program, self.package, "--data", output / UiTestServer.DATA], env=self.context.environment, output=sink)
