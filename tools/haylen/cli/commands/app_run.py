import argparse
import threading
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.server_arguments import ServerArguments
from haylen.core.repository import Repository
from haylen.model.configuration import Configuration
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.pipeline.report_printer import ReportPrinter


class AppRunCommand(Command):
    PATH = ("app", "run")
    LAUNCH_ARGUMENTS = True
    HELP = 'Prepare, build and verify an app for a target, saying each step as it goes, then launch it: a Debug app plays in development with hot reload and the debugger port, and builds and starts again when a native part of a plugin or the C++ of the app changes, and a Release app plays as it ships. The arguments after "--" reach the app as "haylen.launchArguments". Without "--target" a Lua app plays in the player of this machine and a C++ app builds for this machine. The build of the app never compiles the engine, and the command builds the engine SDK first when no installed SDK of these engine sources holds the target. The app builds for the architecture of the device that it plays on alone, such as the ABI of an Android device, unless "--architecture" names others.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser)
        Arguments.add_previous_release(parser)
        Arguments.add_device(parser)
        parser.add_argument(
            "--watch",
            help='The identifier of the watch that the watch app of a companion installs on, which "haylen devices" lists. The watch paired with the device otherwise, or on Android the only watch that adb reaches.',
        )
        ServerArguments.add_address(parser)
        ServerArguments.add_debugger(parser)
        ServerArguments.add_open(parser)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        pipeline = session.pipeline
        request = pipeline.run_request(Arguments.request(arguments, session, arguments.previous_release), arguments.device)
        development = request.configuration is Configuration.DEBUG
        restart = threading.Event() if development else None
        launch = LaunchRequest(
            arguments.device, development, arguments.host, arguments.port, arguments.debugger_port, ServerArguments.page_options(arguments), arguments.launch_arguments, restart, arguments.watch
        )
        while True:
            resolved = pipeline.resolve(request, build_sdk=True)
            pipeline.require(resolved, Operation.RUN)
            product = pipeline.build(pipeline.prepare(resolved))
            report = pipeline.verify(product)
            ReportPrinter.verification(report, session.terminal, f"`{Repository.shown(product.path)}`")

            session.terminal.step(f'Launching "{product.prepared.product.app.name}" on "{request.target}"')
            pipeline.run(product, launch)
            if restart is None or not restart.is_set():
                return {"product": product.describe(), "verification": report.describe()}
            # A native part changed while the app ran, so the run stopped it, and the app builds and starts again.
            restart.clear()
            session.terminal.step("A native part of the app changed, so the app builds and starts again")
