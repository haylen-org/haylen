import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.model.configuration import Configuration
from haylen.sdk.sdk_builder import SdkBuilder


class SdkBuildCommand(Command):
    PATH = ("sdk", "build")
    HELP = 'Build the engine SDK of one or more targets with the engine port that declares them and install it, by default into "build/sdk/<port>-<configuration>", where app builds find it. The app commands that build run it themselves for an SDK that is missing or stale.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--target",
            action="append",
            dest="targets",
            required=True,
            help="A target whose engine to build, which repeats. Every target must belong to one engine port.",
        )
        Arguments.add_config(parser, "the SDK", Configuration.RELEASE.value)
        Arguments.add_keep_going(parser)
        parser.add_argument(
            "--architecture",
            action="append",
            dest="architectures",
            help="An architecture to build, which repeats. The default architectures of the targets otherwise.",
        )
        parser.add_argument(
            "--dynamic-runtime",
            action="store_true",
            help="Build the dynamic runtime of the web SDK, the player of a web editor that loads the engine parts of plugins, as a slice of its own next to the slices that apps link.",
        )
        parser.add_argument(
            "--slices-only",
            action="store_true",
            help='Build the slices without the parts that every slice shares, such as the Android libraries and the shader packages of 3D of the Android SDK, which "sdk join" takes from an SDK that holds them.',
        )
        parser.add_argument("--output", help='The folder to install the SDK into instead of the build folder of the checkout, such as a folder that "HAYLEN_SDK_PATH" names.')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        output = Path(arguments.output).expanduser().resolve() if arguments.output else None
        architectures = tuple(arguments.architectures) if arguments.architectures else None
        manifest = SdkBuilder(session.context, session.registry).build(
            tuple(arguments.targets), Configuration(arguments.config), architectures, output, dynamic_runtime=arguments.dynamic_runtime, slices_only=arguments.slices_only
        )
        return {**manifest.describe(), "folder": str(manifest.folder)}
