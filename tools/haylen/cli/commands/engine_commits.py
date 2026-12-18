import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.engine.commit_hook import CommitHook
from haylen.engine.commit_messages import CommitMessages


class EngineCommitsCommand(Command):
    PATH = ("engine", "commits")
    HELP = 'Check that commit messages are one short lowercase sentence after a type prefix, with no body and no trailer: the commits of a range of git, such as the commits of a push, or with "--message" the message file of the hook "commit-msg", which "--install-hook" installs into the checkout.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        source = parser.add_mutually_exclusive_group(required=True)
        source.add_argument("range", nargs="?", help='The commits to check as a range of git, such as "origin/main..HEAD".')
        source.add_argument("--message", metavar="file", help='The file of the message of a new commit, which git hands the hook "commit-msg".')
        source.add_argument(
            "--install-hook",
            action="store_true",
            help='Install the hook "commit-msg" into the checkout, which every worktree of it shares, so git checks each new message with this command. A different hook of that name stays as it is.',
        )

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        if arguments.install_hook:
            hook = CommitHook(session.context).install()
            return {"hook": str(hook) if hook is not None else None}
        messages = CommitMessages(session.context)
        if arguments.message:
            return messages.check_file(Path(arguments.message))
        return messages.check_range(arguments.range)
