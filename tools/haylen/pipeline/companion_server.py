import abc
import http.client
import socket
from collections.abc import Sequence

from haylen.core.errors.build_error import BuildError
from haylen.core.tooling_context import ToolingContext


class CompanionServer(abc.ABC):
    """A dedicated server that plays on this machine beside what needs the other side of a match, such as the clients of `app run --with-server` and the UI tests of an app. It starts before them, they start once its `/ready` answers, and leaving the block of the server ends it, whatever ended them. A server that ended first fails what passed, and only warns after a failure of its own, which the developer reads first."""

    HOST = "127.0.0.1"
    READY_PATH = "/ready"
    # The variable that names the port of the health checks of every server, which the server of a developer who sets it keeps.
    HEALTH_VARIABLE = "HAYLEN_SERVER_HEALTH_PORT"
    # How long the app of the server may take to play its first complete frame, how often the wait asks and how long one answer may take.
    READY_SECONDS = 60
    POLL_SECONDS = 0.1
    ANSWER_SECONDS = 5
    # The bound of the end of the server, longer than the seconds that the server gives its app to quit.
    STOP_SECONDS = 15

    # How the sentences of the server name it and what plays beside it.
    TITLE = "The server"
    BESIDE = "the app"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.started = False

    def __enter__(self) -> CompanionServer:
        return self

    def __exit__(self, kind: type[BaseException] | None, error: BaseException | None, trace: object) -> None:
        if not self.started:
            return
        status = self.ended()
        if status is None:
            self.end()
            return

        message = f"{self.TITLE} ended {status} before {self.BESIDE} did. {self.report()}"
        if kind is None:
            raise BuildError(message, details=self.details())
        self.context.terminal.warning(message)

    @abc.abstractmethod
    def opening(self) -> str:
        """The title of the step that starts the server."""

    @abc.abstractmethod
    def begin(self, options: Sequence[str]) -> None:
        """Starts the server with the options of its command line that open its health checks."""

    @abc.abstractmethod
    def ended(self) -> str | None:
        """How the server ended by itself, such as `with exit code 3`, or nothing while it plays."""

    @abc.abstractmethod
    def end(self) -> None:
        """Ends the server within `STOP_SECONDS`."""

    @abc.abstractmethod
    def report(self) -> str:
        """The sentence that tells where the log of the server is."""

    def details(self) -> str:
        """The last lines of the log of the server, which the error of a server that ended first shows, or nothing for one whose log stays in a file."""
        return ""

    def play(self) -> None:
        """Starts the server and waits until its app takes players. It fails for a server that ends before that or that takes longer than `READY_SECONDS`."""
        self.context.terminal.step(self.opening())
        named = self.context.environment.get(CompanionServer.HEALTH_VARIABLE, "")
        port = int(named) if named.isdecimal() else CompanionServer.free_port()
        self.begin([] if named.isdecimal() else ["--health-host", CompanionServer.HOST, "--health-port", str(port)])
        self.started = True

        clock = self.context.clock
        deadline = clock.monotonic() + CompanionServer.READY_SECONDS
        while not CompanionServer.is_ready(port):
            status = self.ended()
            if status is not None:
                self.started = False
                raise BuildError(f"{self.TITLE} ended {status} before it was ready for players. {self.report()}", details=self.details())
            if clock.monotonic() >= deadline:
                raise BuildError(f"{self.TITLE} was not ready for players within {CompanionServer.READY_SECONDS} seconds. {self.report()}", details=self.details())
            clock.sleep(CompanionServer.POLL_SECONDS)

    @staticmethod
    def free_port() -> int:
        with socket.create_server((CompanionServer.HOST, 0)) as probe:
            return probe.getsockname()[1]

    @staticmethod
    def is_ready(port: int) -> bool:
        """Whether the health checks of the server on the port answer that its app plays."""
        connection = http.client.HTTPConnection(CompanionServer.HOST, port, timeout=CompanionServer.ANSWER_SECONDS)
        try:
            connection.request("GET", CompanionServer.READY_PATH)
            return connection.getresponse().status == http.client.OK
        except OSError, http.client.HTTPException:
            return False
        finally:
            connection.close()
