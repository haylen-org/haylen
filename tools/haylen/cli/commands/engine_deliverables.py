import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.engine.deliverables import Deliverables
from haylen.model.configuration import Configuration


class EngineDeliverablesCommand(Command):
    PATH = ("engine", "deliverables")
    HELP = "Build everything that ships or serves as an example and that the tests of the engine never compile: the benchmarks and the starter C++ apps, the SDKs of this machine and of the web, the consumer project and every sample that holds C++. It goes on after a part that fails and then names every one."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_config(parser, "the SDKs, which the consumer project and the apps build against", Configuration.RELEASE.value)
        # Every build of a part goes on after a step that failed, so one run names every file that breaks.
        parser.set_defaults(keep_going=True)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        return Deliverables(session.context, session.registry, Configuration(arguments.config)).run()
