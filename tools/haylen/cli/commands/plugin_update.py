import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.resolution.app_plugins import AppPlugins


class PluginUpdateCommand(Command):
    PATH = ("plugin", "update")
    HELP = 'Pin a plugin of an app that comes from a git repository to the commit that its branch or tag names now, or one that comes from a zip archive to the SHA-256 of the file it names now, in "haylen.lock", which every later build takes.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("id", help="The id of the plugin.")
        Arguments.add_app(parser)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        pin = AppPlugins(session.context, folder).update(arguments.id)
        if "sha256" in pin:
            session.terminal.success(f'Pinned the plugin "{arguments.id}" to the archive with the SHA-256 "{pin["sha256"]}".')
        else:
            session.terminal.success(f'Pinned the plugin "{arguments.id}" to the commit "{pin["commit"]}".')
        return {"id": arguments.id, **pin}
