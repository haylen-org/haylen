import argparse
from collections.abc import Mapping

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.engine.command_api import CommandApi
from haylen.engine.public_api import PublicApi


class EngineApiCommand(Command):
    PATH = ("engine", "api")
    HELP = 'Record the public API outside 3D in the list of "engine/api", or check with "--check" that nothing of the list went away or changed.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--check",
            action="store_true",
            help="Fail on a name, an argument, a type or a default of the list that went away or changed, and on something new that callers have to give, instead of writing the list.",
        )
        parser.add_argument("--whole", action="store_true", help='With "--check", fail also on what is new and not in the list yet, as the round before a release does.')
        parser.add_argument("--since", metavar="commit", help='With "--check", fail also when the list itself lost something after this commit, such as "origin/main".')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        commands = [fact for words, parser in session.parsers().items() if words[0] != "engine" for fact in CommandApi.facts(words, parser)]
        api = PublicApi.repository(session.context, commands)
        if arguments.check:
            return api.check(whole=arguments.whole, since=arguments.since)
        return api.record()
