from collections.abc import Mapping
from dataclasses import dataclass


@dataclass(frozen=True)
class LaunchRequest:
    """How `app run` asks a backend to launch a built product: the device by the identifier that `haylen devices` lists, or the default one, whether the app plays in development with the development server, the address and port it listens on, the port of the debugger and the options of the command that only some backends read, such as whether a web page opens in the default browser."""

    # The key of the option of a web page that opens it in the default browser.
    OPEN = "open"

    device: str | None
    development: bool
    host: str
    port: int
    debugger_port: int
    options: Mapping[str, object]
