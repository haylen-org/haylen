import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.model.graphics_api import GraphicsApi
from haylen.model.start_check_request import StartCheckRequest


class AppCheckCommand(Command):
    PATH = ("app", "check")
    LAUNCH_ARGUMENTS = True
    HELP = 'Build an app for a target, verify it and check through the backend of the target that it starts and ends as it should: on the web in a headless browser on WebGPU and WebGL2, or on the API of "--graphics-api", on Android on the device of "--device" or an emulator that it starts, and as a macOS or a Mac Catalyst app on this Mac, where it checks that the app quits when its window closes and when the Dock quits it. The arguments after "--" reach the app as "haylen.launchArguments".'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser, target_required=True)
        Arguments.add_device(parser)
        parser.add_argument("--graphics-api", choices=GraphicsApi.NAMES, help='The graphics API that the pages of the web draw through alone, "webGpu" or "webGl2". Both by default.')
        parser.add_argument(
            "--until-quit",
            action="store_true",
            help="Follow the pages of the web until the app quits by itself, such as an app that runs its own tests, and fail on a status other than 0, instead of a few seconds after its first frame.",
        )

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        request = StartCheckRequest(Arguments.request(arguments, session), arguments.device, arguments.graphics_api, arguments.launch_arguments, arguments.until_quit)
        return session.pipeline.check(request)
