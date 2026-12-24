import argparse
import dataclasses
import functools
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.server_arguments import ServerArguments
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.development.run_builds import RunBuilds
from haylen.development.run_ports import RunPorts
from haylen.development.run_server import RunServer
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.launch_request import LaunchRequest
from haylen.model.product_request import ProductRequest
from haylen.pipeline.app_pipeline import AppPipeline


class AppRunCommand(Command):
    PATH = ("app", "run")
    LAUNCH_ARGUMENTS = True
    HELP = 'Prepare, build and verify an app for a target, saying each step as it goes, then launch it: a Debug app plays in development with hot reload and the debugger port, and builds again while it runs and then starts again when a native part of a plugin or the C++ of the app changes, and a Release app plays as it ships. The arguments after "--" reach the app as "haylen.launchArguments". Without "--target" a Lua app plays in the player of this machine and a C++ app builds for this machine. The build of the app never compiles the engine, and the command builds the engine SDK first when no installed SDK of these engine sources holds the target. The app builds for the architecture of the device that it plays on alone, such as the ABI of an Android device, unless "--architecture" names others. With "--with-server" the dedicated server of the app plays beside it.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser)
        Arguments.add_previous_release(parser)
        Arguments.add_device(parser)
        Arguments.add_watch(parser)
        ServerArguments.add_address(parser)
        ServerArguments.add_debugger(parser)
        ServerArguments.add_companion(parser)
        ServerArguments.add_open(parser)

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        pipeline = session.pipeline
        request = pipeline.run_request(Arguments.request(arguments, session, arguments.previous_release), arguments.device)
        with RunPorts(session.terminal, request.app_folder, arguments.host) as ports:
            debugged = request.configuration is Configuration.DEBUG and AppManifest.load(request.app_folder, request.profile).serves_debugger
            launch = AppRunCommand.launch(arguments, request, ports, debugged)
            server = AppRunCommand.server(arguments, pipeline, request, launch, ports, debugged)
            if server is None:
                return AppRunCommand.play(launch, RunBuilds(pipeline, request), None, ports)

            built = server.build()
            with server:
                return {**AppRunCommand.play(launch, RunBuilds(pipeline, request), server, ports), "server": built.describe()}

    @staticmethod
    def launch(arguments: argparse.Namespace, request: ProductRequest, ports: RunPorts, debugged: bool) -> LaunchRequest:
        """The launch of the app on the ports that it takes, with one for the debugger when the run has a debugger."""
        port = ports.take("the run", "--port", arguments.port, ServerArguments.PORT)
        debugger_port = ports.take("the debugger", "--debugger-port", arguments.debugger_port, ServerArguments.DEBUGGER_PORT) if debugged else 0
        return LaunchRequest(
            arguments.device,
            request.configuration is Configuration.DEBUG,
            arguments.host,
            port,
            debugger_port,
            ServerArguments.page_options(arguments),
            arguments.launch_arguments,
            arguments.watch,
        )

    @staticmethod
    def server(arguments: argparse.Namespace, pipeline: AppPipeline, request: ProductRequest, launch: LaunchRequest, ports: RunPorts, debugged: bool) -> RunServer | None:
        """The dedicated server that the command plays beside the app, or nothing without `--with-server`, whose options and ports are checked before anything builds."""
        if not arguments.with_server:
            if arguments.server_port is not None:
                raise InvalidOptionError('The option "--server-port" names the port of the server that "--with-server" plays beside the app. Add "--with-server" to the command.')
            return None
        if request.configuration is not Configuration.DEBUG:
            raise InvalidOptionError(
                'The server of "--with-server" plays in development, where the app and the server take the saved files, so the command takes no "--config Release". Build the Release of the server with "haylen app package --target server".'
            )
        if request.target == RunServer.TARGET:
            raise InvalidOptionError('The target "server" is the server itself, so "--with-server" has no app to play it beside. Name the target of a client, or leave out "--with-server".')

        port = ports.take("the server", "--server-port", arguments.server_port, ServerArguments.SERVER_PORT, datagrams=True)
        # The debugger of the server listens after the one of the app.
        debugger_port = ports.take("the debugger of the server", "--debugger-port", None, launch.debugger_port + 1) if debugged else 0
        return RunServer(pipeline, request, port, debugger_port, arguments.launch_arguments)

    @staticmethod
    def play(launch: LaunchRequest, builds: RunBuilds, server: RunServer | None, ports: RunPorts) -> Mapping[str, object]:
        """Builds the app, starts the server that plays beside it once the build passed, and launches the app until it ends."""
        built = builds.build(builds.request)
        ports.release()
        if launch.development:
            launch = dataclasses.replace(launch, follow_native=builds.follow)
        if server is not None:
            server.play()
            launch = dataclasses.replace(launch, server_port=server.port, follow_native=functools.partial(server.follow_app, builds))
        product, report = builds.play(*built, launch)
        return {"product": product.describe(), "verification": report.describe()}
