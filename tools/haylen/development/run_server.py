import dataclasses
import socket
import threading
from collections.abc import Callable, Sequence

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.labeled_terminal import LabeledTerminal
from haylen.development.development_address import DevelopmentAddress
from haylen.development.run_builds import RunBuilds
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.model.product_request import ProductRequest
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.companion_server import CompanionServer


class RunServer(CompanionServer):
    """The dedicated server of an app that plays in development beside the app of `haylen app run --with-server`, which reaches it at the address of its launch argument `--server`, while the server reads the port of the match from `--port`. The server has a development server of its own, so a saved file reloads in both, and a change of a native file builds and starts each of them again. Its lines carry a mark in the log, and it takes no keys. A server that ends by itself stops the app, and the run fails with the last lines of the server."""

    TARGET = "server"
    LABEL = "server"
    LAST_PORT = 65535

    def __init__(self, pipeline: AppPipeline, request: ProductRequest, port: int, debugger_port: int, arguments: tuple[str, ...]) -> None:
        """Takes the request of the app, whose server builds from the same folder, profile and engine, the port of the match, the port of the debugger of the server and the launch arguments that the server gets as the app does."""
        super().__init__(pipeline.context)
        self.port = port
        self.debugger_port = debugger_port
        self.arguments = arguments
        self.terminal = LabeledTerminal(pipeline.context.terminal, pipeline.context.environment, RunServer.LABEL)
        request = pipeline.run_request(dataclasses.replace(request, target=RunServer.TARGET, architectures=None), None)
        self.builds = RunBuilds(pipeline, request)
        self.built: tuple[BuildProduct, VerificationReport] | None = None
        self.thread: threading.Thread | None = None
        self.launch: LaunchRequest | None = None
        # What the server and the app stop with, which each of their runs hands over as it starts, and whether the command ends the server.
        self.stop_server: Callable[[], None] | None = None
        self.stop_app: Callable[[], None] | None = None
        self.ending = False
        self.failure = ""
        self.lock = threading.Lock()

    @staticmethod
    def check_port(port: int) -> None:
        """Fails for a number that is no port and when something on this machine uses the port of the match already, over TCP or over UDP, before anything builds."""
        if not 1 <= port <= RunServer.LAST_PORT:
            raise InvalidOptionError(f'The option "--server-port" takes a port from 1 to {RunServer.LAST_PORT}, not {port}.')
        taken = InvalidOptionError(f'The server cannot listen on port {port}, which something else on this machine uses. Stop it, or pick another port with "--server-port".')
        with socket.socket() as probe:
            if probe.connect_ex((DevelopmentAddress.LOOPBACK, port)) == 0:
                raise taken
        try:
            socket.create_server((DevelopmentAddress.EVERY_ADDRESS, port)).close()
            with socket.socket(type=socket.SOCK_DGRAM) as probe:
                probe.bind((DevelopmentAddress.EVERY_ADDRESS, port))
        except OSError as error:
            raise taken from error

    def build(self) -> BuildProduct:
        """Builds the server, before the command builds the app that plays with it."""
        self.built = self.builds.build(self.builds.request)
        return self.built[0]

    def opening(self) -> str:
        return f"Starting the server that plays beside the app, on port {self.port}"

    def begin(self, options: Sequence[str]) -> None:
        self.launch = LaunchRequest(
            device=None,
            development=True,
            host=None,
            port=0,
            debugger_port=self.debugger_port,
            options={LaunchRequest.SERVER_OPTIONS: tuple(options)},
            arguments=(LaunchRequest.PORT_ARGUMENT, str(self.port), *self.arguments),
            follow_native=self.follow_server,
            terminal=self.terminal,
        )
        self.thread = threading.Thread(target=self.run, daemon=True)
        self.thread.start()

    def run(self) -> None:
        """Plays the server until it ends, on a thread of its own, and stops the app once a server ended that the command did not end."""
        product, report = self.built
        try:
            self.builds.play(product, report, self.launch)
        except HaylenError as error:
            self.failure = error.message
            self.terminal.error(error.message, error.details)
        with self.lock:
            stop = None if self.ending else self.stop_app
        if stop is not None:
            stop()

    def follow_server(self, stop: Callable[[], None], stopped: threading.Event) -> None:
        """Takes the stop of a run of the server and watches its native files. A run that starts while the command ends the server stops at once."""
        with self.lock:
            self.stop_server = stop
            ending = self.ending
        self.builds.follow(stop, stopped)
        if ending:
            stop()

    def follow_app(self, builds: RunBuilds, stop: Callable[[], None], stopped: threading.Event) -> None:
        """Takes the stop of a run of the app and watches its native files. A run that starts after the server ended stops at once."""
        with self.lock:
            self.stop_app = stop
        builds.follow(stop, stopped)
        if self.ended() is not None:
            stop()

    def ended(self) -> str | None:
        if self.thread.is_alive():
            return None
        return "with an error" if self.failure else "by itself"

    def end(self) -> None:
        """Asks the server to stop, which tells its app, and asks again once the bound passes, which stops the server at once."""
        with self.lock:
            self.ending = True
            stop = self.stop_server
        for _ in range(2):
            if stop is not None:
                stop()
            self.thread.join(CompanionServer.STOP_SECONDS)
            if not self.thread.is_alive():
                return
        self.context.terminal.warning(f"{self.TITLE} still runs. End its process in the list of the programs of this machine.")

    def report(self) -> str:
        return self.failure or "Its last lines show why."

    def details(self) -> str:
        return "\n".join(self.terminal.tail)
