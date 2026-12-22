import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.pipeline.plugin_tests import PluginTests


class PluginTestCommand(Command):
    PATH = ("plugin", "test")
    HELP = 'Build the tests of a plugin, the CMake project of its folder "tests", against the desktop SDK of this machine and run them, with the fakes of the services of the plugin contract in place of the engine.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("folder", help='The folder of the plugin, whose folder "tests" holds the CMake project of its tests.')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        result = PluginTests(session.context, session.registry).run(Path(arguments.folder).expanduser().resolve())
        session.terminal.success(f'The tests of the plugin "{result.id}" passed.')
        return {"id": result.id, "program": str(result.program)}
