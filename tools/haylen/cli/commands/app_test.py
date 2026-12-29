import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.ui_test_request import UiTestRequest


class AppTestCommand(Command):
    PATH = ("app", "test")
    HELP = 'Build an app for a target, verify it and run its UI tests through the backend of the target: the Swift tests of its folder "ui-tests/apple" on an Apple simulator or device or on this Mac as a macOS or a Mac Catalyst app, the Kotlin tests of its folder "ui-tests/android" on Android, the Python tests of its folder "ui-tests/windows" or "ui-tests/linux" on this Windows or Linux machine, or the JavaScript tests of its folder "ui-tests/web" in a headless browser. The app builds for the device that the tests run on.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser, target_required=True)
        Arguments.add_device(parser)
        Arguments.add_watch(parser)
        parser.add_argument(
            "--ui-test",
            metavar="class",
            dest="ui_tests",
            action="append",
            default=[],
            help='A class of the UI tests to run alone, which repeats, such as "CameraTests", so a device runs only the tests that need its hardware. Every class by default.',
        )
        Arguments.add_device_farm(parser, "the UI tests", '"--target android" or "ios"')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        if arguments.device_farm and arguments.ui_tests:
            raise InvalidOptionError('Device Farm runs every class of the UI tests, so "--device-farm" takes no "--ui-test".')
        if arguments.device_farm and arguments.device:
            raise InvalidOptionError('Device Farm picks its devices by the names of "--device-farm", so it takes no "--device".')
        request = UiTestRequest(Arguments.request(arguments, session), arguments.device, tuple(arguments.device_farm), tuple(arguments.ui_tests), arguments.watch)
        return session.pipeline.test(request)
