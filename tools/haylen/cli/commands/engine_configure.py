import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cmake.engine_tree import EngineTree
from haylen.core.repository import Repository
from haylen.engine.commit_hook import CommitHook
from haylen.model.configuration import Configuration


class EngineConfigureCommand(Command):
    PATH = ("engine", "configure")
    HELP = 'Configure the build tree of the engine of this machine under "build/engine", with its tests, benchmarks, tools and player, for developing the engine, and install the hook "commit-msg" that checks the message of every commit. Apps never build against it, since "haylen sdk build" makes their SDKs.'

    @staticmethod
    def add_tree(parser: argparse.ArgumentParser) -> None:
        Arguments.add_config(parser, "the tree", Configuration.DEBUG.value, EngineTree.CONFIGURATIONS)
        parser.add_argument("--sanitizer", choices=EngineTree.SANITIZERS, help="A tree of its own with AddressSanitizer and UndefinedBehaviorSanitizer, or with ThreadSanitizer.")
        parser.add_argument("--xcode", action="store_true", help="A tree of its own with the Xcode generator on macOS, for debugging the engine in Xcode.")

    @staticmethod
    def tree(arguments: argparse.Namespace, session: CommandSession) -> tuple[EngineTree, list[object]]:
        tree = EngineTree(session.context, EngineTree.host_name(arguments.config, arguments.sanitizer, "xcode" if arguments.xcode else ""))
        return tree, tree.command(arguments.config, *EngineTree.host_options(arguments.sanitizer, arguments.xcode))

    def configure(self, parser: argparse.ArgumentParser) -> None:
        EngineConfigureCommand.add_tree(parser)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        tree, command = EngineConfigureCommand.tree(arguments, session)
        tree.tree.clear_for(EngineTree.compilers_of(command))
        tree.configure(command)
        session.terminal.success(f"Configured the engine in `{Repository.shown(tree.folder)}`.")
        hook = CommitHook(session.context).install()
        return {"tree": str(tree.folder), "hook": str(hook) if hook is not None else None}
