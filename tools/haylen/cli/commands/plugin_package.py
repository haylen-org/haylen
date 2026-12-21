import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.repository import Repository
from haylen.pipeline.plugin_packaging import PluginPackaging


class PluginPackageCommand(Command):
    PATH = ("plugin", "package")
    HELP = "Write a copy of a plugin whose engine part ships as prebuilt binaries instead of its source, built for each target with the SDK of this engine, so a closed plugin reaches apps without its code. A run for other targets into the same folder adds their binaries."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("folder", help="The folder of the plugin, whose engine part names its CMake project.")
        parser.add_argument("--target", action="append", dest="targets", required=True, help='A target to build the binaries for, such as "ios" or "android", which repeats.')
        parser.add_argument("--architecture", action="append", dest="architectures", help="An architecture to build, which repeats. The default architectures of each target otherwise.")
        parser.add_argument("--output", required=True, help="The folder of the copy of the plugin, outside the plugin.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Path(arguments.folder).expanduser().resolve()
        output = Path(arguments.output).expanduser().resolve()
        architectures = tuple(arguments.architectures) if arguments.architectures else None
        binaries = PluginPackaging(session.context, session.registry).package(folder, tuple(arguments.targets), architectures, output)
        for slice in binaries.slices:
            session.terminal.info(f"Holds {slice.text} in `{Repository.shown(binaries.path(slice.file))}`.")
        session.terminal.success(f'Packaged the plugin "{binaries.id}" into `{Repository.shown(output)}`.')
        return {"id": binaries.id, "folder": str(output), "contract": binaries.contract, "slices": [slice.describe() for slice in binaries.slices]}
