import threading
import urllib.parse
from collections.abc import Callable, Mapping
from dataclasses import dataclass

from haylen.core.terminal import Terminal


@dataclass(frozen=True)
class LaunchRequest:
    """How `app run` asks a backend to launch a built product: the device by the identifier that `haylen devices` lists, or the default one, whether the app plays in development with the development server, the address that the command names for it, or none, and the port it listens on, the port of the debugger, the launch arguments that the app reads as `haylen.launchArguments`, the watch that the watch app of a companion installs on by the identifier that `haylen devices` lists, or the watch paired with the device, the options of the command that only some backends read, such as whether a web page opens in the default browser, and in development the watch of the native files of the app, which the run starts with the function that stops it and the event that ends the watch, so the command builds the app again beside the one that runs and starts it once the build passed. An app that a server plays beside takes the port of that server, and the server prints into a terminal of its own and takes no keys, which belong to the app."""

    # The key of the option of a web page that opens it in the default browser.
    OPEN = "open"
    # The key of the option with the words of the command line of a dedicated server that come before the launch arguments of its app, such as those of its health checks.
    SERVER_OPTIONS = "serverOptions"
    # The launch arguments that name the port of the match to the app of the server, and the address and the port of the server to the app that joins it.
    PORT_ARGUMENT = "--port"
    SERVER_ARGUMENT = "--server"

    device: str | None
    development: bool
    host: str | None
    port: int
    debugger_port: int
    options: Mapping[str, object]
    arguments: tuple[str, ...] = ()
    watch: str | None = None
    follow_native: Callable[[Callable[[], None], threading.Event], None] | None = None
    server_port: int | None = None
    terminal: Terminal | None = None

    def server_address(self, host: str) -> str | None:
        """The address and the port of the server that plays beside the app, where the app reaches this machine at a host, or nothing for an app that plays alone."""
        return LaunchRequest.authority(host, self.server_port) if self.server_port is not None else None

    def arguments_at(self, host: str) -> tuple[str, ...]:
        """The launch arguments of the app, after the address of the server that plays beside it when one does, where the app reaches this machine at a host."""
        address = self.server_address(host)
        return self.arguments if address is None else (LaunchRequest.SERVER_ARGUMENT, address, *self.arguments)

    @staticmethod
    def authority(host: str, port: int) -> str:
        """A host and its port as an address writes them, with an IPv6 address in brackets."""
        return f"[{host}]:{port}" if ":" in host else f"{host}:{port}"

    @staticmethod
    def address_parameters(arguments: tuple[str, ...]) -> tuple[str, ...]:
        """The parameters of the address of a web page that hand the page the launch arguments, one `argument` for each in order, which the page reads into `haylen.launchArguments`."""
        return tuple(f"argument={urllib.parse.quote(argument, safe='')}" for argument in arguments)
