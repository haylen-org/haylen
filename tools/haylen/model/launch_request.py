import threading
import urllib.parse
from collections.abc import Callable, Mapping
from dataclasses import dataclass


@dataclass(frozen=True)
class LaunchRequest:
    """How `app run` asks a backend to launch a built product: the device by the identifier that `haylen devices` lists, or the default one, whether the app plays in development with the development server, the address that the command names for it, or none, and the port it listens on, the port of the debugger, the launch arguments that the app reads as `haylen.launchArguments`, the watch that the watch app of a companion installs on by the identifier that `haylen devices` lists, or the watch paired with the device, the options of the command that only some backends read, such as whether a web page opens in the default browser, and in development the watch of the native files of the app, which the run starts with the function that stops it and the event that ends the watch, so the command builds the app again beside the one that runs and starts it once the build passed."""

    # The key of the option of a web page that opens it in the default browser.
    OPEN = "open"

    device: str | None
    development: bool
    host: str | None
    port: int
    debugger_port: int
    options: Mapping[str, object]
    arguments: tuple[str, ...] = ()
    watch: str | None = None
    follow_native: Callable[[Callable[[], None], threading.Event], None] | None = None

    @staticmethod
    def address_parameters(arguments: tuple[str, ...]) -> tuple[str, ...]:
        """The parameters of the address of a web page that hand the page the launch arguments, one `argument` for each in order, which the page reads into `haylen.launchArguments`."""
        return tuple(f"argument={urllib.parse.quote(argument, safe='')}" for argument in arguments)
