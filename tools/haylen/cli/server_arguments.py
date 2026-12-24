import argparse

from haylen.development.site_server import SiteServer
from haylen.model.launch_request import LaunchRequest


class ServerArguments:
    """The options of the commands that serve an app or a site, with the same names and defaults everywhere, which reach a backend in the options of its `LaunchRequest`."""

    PORT = 8000
    DEBUGGER_PORT = 4711
    SERVER_PORT = 7400
    EMBEDDER_POLICIES = ("require-corp", "credentialless", SiteServer.NO_POLICY)
    OPENER_POLICIES = (SiteServer.NO_POLICY, "same-origin-allow-popups", "same-origin")
    RUN_HOST_HELP = 'Address that the web server of a web page and the development server of a Debug run listen on, 127.0.0.1 by default. The address of this machine on the local network lets phones and other computers open a page, which then runs without sound, because browsers offer "AudioWorklet" only to pages served over https or from "localhost". A device on the local network reaches the development server on every address of this machine unless it names one.'
    RUN_PORT_HELP = "Port of the web server of a web page and of the development server of a Debug run,"

    @staticmethod
    def add_address(parser: argparse.ArgumentParser, host_help: str = RUN_HOST_HELP, port_help: str = RUN_PORT_HELP) -> None:
        """Adds `--host` and `--port`, with the help of `app run` unless a command describes them its own way. The host stays `None` until the person names one, so `DevelopmentAddress` picks the address for how the app reaches this machine, and so does every port, which `RunPorts` picks. The help of the port ends with its default."""
        parser.add_argument("--host", help=host_help)
        parser.add_argument("--port", type=int, help=f"{port_help} {ServerArguments.PORT} by default, or the next free one.")

    @staticmethod
    def add_debugger(parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--debugger-port",
            type=int,
            help=f"Port of this machine that an editor attaches its debugger to with the Debug Adapter Protocol, in the Debug configuration, {ServerArguments.DEBUGGER_PORT} by default, or the next free one, which the summary of the run names. The development server carries the messages of the editor to the app.",
        )

    @staticmethod
    def add_companion(parser: argparse.ArgumentParser) -> None:
        """Adds the dedicated server that plays beside the app, with the port of its match."""
        parser.add_argument(
            "--with-server",
            action="store_true",
            help='Build the dedicated server of the app too, start it first and end it with the app. The server reads the port of its match from its launch argument "--port", and the app the address of the server from "--server". A saved file reloads in both, and the lines of the server carry a mark in the log.',
        )
        parser.add_argument(
            "--server-port",
            type=int,
            help=f'Port of the match of the server of "--with-server", {ServerArguments.SERVER_PORT} by default, or the next free one.',
        )

    @staticmethod
    def add_open(parser: argparse.ArgumentParser) -> None:
        parser.add_argument("--open", action="store_true", help="Open the web page in the default browser.")

    @staticmethod
    def add_policies(parser: argparse.ArgumentParser) -> None:
        """Adds the isolation headers of a folder whose site names no headers of its own, since the site of an app names them in its `headers.json`."""
        parser.add_argument(
            "--coep",
            default=SiteServer.NO_POLICY,
            choices=ServerArguments.EMBEDDER_POLICIES,
            help='The "Cross-Origin-Embedder-Policy" header of a folder without "headers.json", none by default, since the single-threaded runtime needs no cross-origin isolation and "require-corp" blocks the third-party scripts of plugins, such as those of ads and sign-in, which send no resource policy. A policy with "--coop same-origin" isolates the page for "SharedArrayBuffer" and threads.',
        )
        parser.add_argument(
            "--coop",
            default=SiteServer.NO_POLICY,
            choices=ServerArguments.OPENER_POLICIES,
            help='The "Cross-Origin-Opener-Policy" header of a folder without "headers.json", none by default, since the single-threaded runtime needs no cross-origin isolation and "same-origin" cuts the page off from the sign-in and payment popups of plugins. The value "same-origin" with a "--coep" policy isolates the page for "SharedArrayBuffer" and threads.',
        )

    @staticmethod
    def page_options(arguments: argparse.Namespace) -> dict[str, object]:
        """The options of a launch that the web backend reads from the options of `add_open`."""
        return {LaunchRequest.OPEN: arguments.open}
