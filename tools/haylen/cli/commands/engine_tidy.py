import argparse
from collections.abc import Mapping

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.engine.suite_shard import SuiteShard
from haylen.engine.tidy import Tidy


class EngineTidyCommand(Command):
    PATH = ("engine", "tidy")
    HELP = 'Check the sources of the engine, of its Lua layer and of its host tools against the rules of the code of ".clang-tidy", such as the names of types and members, with "clang-tidy".'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("paths", nargs="*", metavar="path", help="The files or folders to check, every source by default.")
        parser.add_argument("--llvm", help='The "bin" folder of the LLVM whose "clang-tidy" runs, which "HAYLEN_LLVM" also names, or else the LLVM of a package manager.')

        parser.add_argument("--shard", type=SuiteShard.parse, metavar="index/count", help='Check one of the equal parts of the sources, such as "2/4", so several machines check them side by side.')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        return Tidy(session.context).run(arguments.paths, arguments.llvm, arguments.shard)
