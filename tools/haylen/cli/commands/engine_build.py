import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.commands.engine_configure import EngineConfigureCommand
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.engine.gcc_check import GccCheck


class EngineBuildCommand(Command):
    PATH = ("engine", "build")
    HELP = 'Configure the build tree of the engine of this machine when it needs it and build it, or one CMake target of it with "--cmake-target". With "--compiler gcc" it compiles every source of every target with the GCC of this Linux machine and warnings as errors instead, without linking.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        EngineConfigureCommand.add_tree(parser)
        parser.add_argument("--cmake-target", action="append", dest="targets", help='A CMake target to build, such as "haylen-tests", which repeats. Every target by default.')
        Arguments.add_keep_going(parser)
        parser.add_argument(
            "--compiler",
            choices=(GccCheck.SUFFIX,),
            help="Compile every source of every target of the engine with the GCC of this Linux machine and warnings as errors, without linking, in a tree of its own.",
        )

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        if arguments.compiler:
            if arguments.targets or arguments.sanitizer or arguments.xcode or arguments.keep_going:
                raise InvalidOptionError('The option "--compiler" compiles every target of the engine of this machine with another compiler, so it takes "--config" alone.')
            return GccCheck(session.context).run(arguments.config)

        tree, command = EngineConfigureCommand.tree(arguments, session)
        tree.ensure(command)
        targets = arguments.targets or []
        tree.build(targets, arguments.config)
        session.terminal.success(f"Built the engine in `{Repository.shown(tree.folder)}`.")
        return {"tree": str(tree.folder), "targets": targets}
