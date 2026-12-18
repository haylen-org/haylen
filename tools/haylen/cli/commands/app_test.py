import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.ui_test_request import UiTestRequest


class AppTestCommand(Command):
    PATH = ("app", "test")
    HELP = 'Build an app for a target, verify it and run its UI tests through the backend of the target: the Swift tests of its folder "ui-tests/apple" on an Apple simulator or device or on this Mac as a macOS or a Mac Catalyst app, the Kotlin tests of its folder "ui-tests/android" on Android, or the Python tests of its folder "ui-tests/windows" on this Windows machine. The app builds for the device that the tests run on.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser, target_required=True)
        Arguments.add_device(parser)
        parser.add_argument(
            "--ui-test",
            metavar="class",
            dest="ui_tests",
            action="append",
            default=[],
            help='A class of the UI tests to run alone, which repeats, such as "CameraTests", so a device runs only the tests that need its hardware. Every class by default.',
        )
        parser.add_argument(
            "--device-farm",
            metavar="devices",
            type=AppTestCommand.farm_devices,
            default=(),
            help='Run the UI tests on the devices of AWS Device Farm that this list names, separated by commas, such as "Google Pixel 9,Samsung Galaxy S24", with "--target android" or "ios", instead of a device of this machine. The AWS command line takes its credentials from the environment.',
        )

    @staticmethod
    def farm_devices(value: str) -> tuple[str, ...]:
        """The names of the devices of Device Farm in a list separated by commas."""
        return tuple(name.strip() for name in value.split(",") if name.strip())

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        if arguments.device_farm and arguments.ui_tests:
            raise InvalidOptionError('Device Farm runs every class of the UI tests, so "--device-farm" takes no "--ui-test".')
        if arguments.device_farm and arguments.device:
            raise InvalidOptionError('Device Farm picks its devices by the names of "--device-farm", so it takes no "--device".')
        request = UiTestRequest(Arguments.request(arguments, session), arguments.device, arguments.device_farm, tuple(arguments.ui_tests))
        return session.pipeline.test(request)
