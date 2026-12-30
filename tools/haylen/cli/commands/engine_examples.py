import argparse
from collections.abc import Mapping

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.engine.cpp_example_check import CppExampleCheck


class EngineExamplesCommand(Command):
    PATH = ("engine", "examples")
    HELP = "Check that the C++ examples of the docs that bring their includes compile against the public headers, without building the engine."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("paths", nargs="*", metavar="path", help='The pages or folders of "docs" to check, every page by default.')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        return CppExampleCheck(session.context).run(arguments.paths)
