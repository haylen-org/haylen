import argparse
import webbrowser
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.server_arguments import ServerArguments
from haylen.core.errors.development_error import DevelopmentError
from haylen.core.repository import Repository
from haylen.development.development_address import DevelopmentAddress
from haylen.development.development_reach import DevelopmentReach
from haylen.development.run_ports import RunPorts
from haylen.development.site_server import SiteServer


class ServeCommand(Command):
    PATH = ("serve",)
    HELP = "Serve a folder with the headers that WebAssembly pages need, until Ctrl+C stops the server."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("folder", nargs="?", default=".", help="The folder of the web page, the current folder by default.")
        ServerArguments.add_address(
            parser,
            'Address that the web server listens on, 127.0.0.1 by default. The address of this machine on the local network lets phones and other computers open the page, which then runs without sound, because browsers offer "AudioWorklet" only to pages served over https or from "localhost".',
            "Port of the web server,",
        )
        ServerArguments.add_policies(parser)
        ServerArguments.add_open(parser)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Path(arguments.folder).expanduser().resolve()
        if not folder.is_dir():
            raise DevelopmentError(f"The folder `{Repository.shown(folder)}` does not exist. Name the folder of a web page.")

        address = DevelopmentAddress.of(DevelopmentReach.LOOPBACK, arguments.host)
        with RunPorts(session.terminal, host=arguments.host) as ports:
            port = ports.take("the web server", "--port", arguments.port, ServerArguments.PORT)
        with SiteServer(folder, address.listen, port, arguments.coep, arguments.coop) as server:
            session.terminal.success(f"Serving `{Repository.shown(folder)}` at `{server.url}`")
            session.terminal.info("Press Ctrl+C to stop the server.")
            if arguments.open:
                webbrowser.open(server.url)
            server.serve()
        return {"folder": str(folder), "url": server.url}
