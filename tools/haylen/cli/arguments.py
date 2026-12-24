import argparse
from pathlib import Path

from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest


class Arguments:
    """The arguments that several commands share, with the same names and defaults everywhere: the app folder, the target, the configurations, the architectures, the build profile and the device. Every command that acts on an app takes its folder as the positional `app`, and every command that builds names its configuration with `add_config`."""

    # The configurations of apps and SDKs.
    CONFIGURATIONS = Configuration.names()

    @staticmethod
    def add_app(parser: argparse.ArgumentParser) -> None:
        parser.add_argument("app", nargs="?", default=".", help='The app folder, which holds "haylen.json", the current folder by default.')

    @staticmethod
    def add_product(parser: argparse.ArgumentParser, target_required: bool = False, configuration: Configuration = Configuration.DEBUG) -> None:
        Arguments.add_app(parser)
        parser.add_argument(
            "--target",
            required=target_required,
            help='The target by its name, such as "ios-simulator", which "haylen doctor" lists. Without it a command takes the default target of the kind of the app on this machine.',
        )
        Arguments.add_config(parser, "the app", configuration.value)
        Arguments.add_config(parser, "the engine SDK", Configuration.RELEASE.value, option="--engine-config")
        parser.add_argument(
            "--architecture",
            action="append",
            dest="architectures",
            help="An architecture to build, which repeats. The default architectures of the target otherwise.",
        )
        Arguments.add_profile(parser)

    @staticmethod
    def add_profile(parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--profile", help='The build profile of the "profiles" of "haylen.json", whose plugins, parameters and package formats the app takes. The plugins of the app alone otherwise.'
        )

    @staticmethod
    def add_config(parser: argparse.ArgumentParser, subject: str, default: str, choices: tuple[str, ...] = CONFIGURATIONS, option: str = "--config") -> None:
        """Adds the configuration of what a command builds, such as an app, an SDK or a tree of the engine, with its choices and its default."""
        parser.add_argument(option, default=default, choices=choices, help=f'The configuration of {subject}, "{default}" by default.')

    @staticmethod
    def add_keep_going(parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--keep-going",
            action="store_true",
            help="Let the build go on after a step that failed, such as the compile of a source, and name every step that failed at the end, where the build tree uses Ninja. The command still fails, and nothing that needs the build runs.",
        )

    @staticmethod
    def add_device(parser: argparse.ArgumentParser) -> None:
        parser.add_argument("--device", help='The identifier of the simulator, emulator or device, which "haylen devices" lists. The default device of the target otherwise.')

    @staticmethod
    def add_watch(parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--watch",
            help='The identifier of the watch of the watch app of a companion, which "haylen devices" lists. The watch paired with the device otherwise, or on Android the only watch that adb reaches.',
        )

    @staticmethod
    def add_device_farm(parser: argparse.ArgumentParser, subject: str, targets: str) -> None:
        """Adds the devices of AWS Device Farm that a command runs what it names on, instead of a device of this machine."""
        parser.add_argument(
            "--device-farm",
            metavar="devices",
            type=Arguments.farm_devices,
            default=(),
            help=f'Run {subject} on the devices of AWS Device Farm that this list names, separated by commas, such as "Google Pixel 9,Samsung Galaxy S24", with {targets}, instead of a device of this machine. The AWS command line takes its credentials from the environment.',
        )

    @staticmethod
    def count(value: str) -> int:
        """A whole number of 1 or more, such as the jobs of a build."""
        if not value.isdecimal() or int(value) == 0:
            raise argparse.ArgumentTypeError(f'The value "{value}" is no whole number of 1 or more.')
        return int(value)

    @staticmethod
    def farm_devices(value: str) -> tuple[str, ...]:
        """The names of the devices of Device Farm in a list separated by commas."""
        return tuple(name.strip() for name in value.split(",") if name.strip())

    @staticmethod
    def add_previous_release(parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--previous-release",
            metavar="folder",
            help="The folder of the protected release that shipped last, which a Release build follows so the chunks that did not change keep their shards, such as the release that continuous integration keeps. The last release of the build folder otherwise.",
        )

    @staticmethod
    def app_folder(arguments: argparse.Namespace) -> Path:
        folder = Path(arguments.app).expanduser().resolve()
        if not AppManifest.is_app(folder):
            shown = "current folder" if folder == Path.cwd() else f"folder `{Repository.shown(folder)}`"
            raise InvalidManifestError(f'The {shown} holds no "{AppManifest.FILE}". Name the folder of an app, or create one with "haylen app new <folder>".')
        return folder

    @staticmethod
    def request(arguments: argparse.Namespace, session: CommandSession, previous_release: str | None = None) -> ProductRequest:
        """The request of the product arguments, with the release that a Release build follows when a command takes `--previous-release`."""
        folder = Arguments.app_folder(arguments)
        target = arguments.target or session.registry.default_target(AppManifest.load(folder, arguments.profile).kind).name
        architectures = tuple(arguments.architectures) if arguments.architectures else None
        configuration = Configuration(arguments.config)
        previous = None
        if previous_release is not None:
            if configuration is not Configuration.RELEASE:
                raise InvalidOptionError('The option "--previous-release" names the release that a Release build follows, so it takes "--config Release".')
            previous = Path(previous_release).expanduser().resolve()
            if not previous.is_dir():
                raise InvalidOptionError(f'The option "--previous-release" names `{previous}`, which is no folder. Name the folder of the protected release that shipped last.')
        return ProductRequest(folder, target, configuration, Configuration(arguments.engine_config), architectures, previous, arguments.profile)
