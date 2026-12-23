import threading
import urllib.parse
from collections.abc import Mapping
from dataclasses import dataclass


@dataclass(frozen=True)
class LaunchRequest:
    """How `app run` asks a backend to launch a built product: the device by the identifier that `haylen devices` lists, or the default one, whether the app plays in development with the development server, the address and port it listens on, the port of the debugger, the launch arguments that the app reads as `haylen.launchArguments`, the watch that the watch app of a companion installs on by the identifier that `haylen devices` lists, or the watch paired with the device, the options of the command that only some backends read, such as whether a web page opens in the default browser, and in development the event that the run sets when a native part of the app changed, after it stopped, so the command builds the app again and starts it, with the stamp that the native files of the app had before its build, so a file that the developer saves while the app builds counts as changed."""

    # The key of the option of a web page that opens it in the default browser.
    OPEN = "open"

    device: str | None
    development: bool
    host: str
    port: int
    debugger_port: int
    options: Mapping[str, object]
    arguments: tuple[str, ...] = ()
    restart: threading.Event | None = None
    watch: str | None = None
    native_stamp: str = ""

    @staticmethod
    def address_parameters(arguments: tuple[str, ...]) -> tuple[str, ...]:
        """The parameters of the address of a web page that hand the page the launch arguments, one `argument` for each in order, which the page reads into `haylen.launchArguments`."""
        return tuple(f"argument={urllib.parse.quote(argument, safe='')}" for argument in arguments)
