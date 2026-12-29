import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.content.package_assets import PackageAssets
from haylen.core.repository import Repository
from haylen.resolution.app_package import AppPackage


class AppZipCommand(Command):
    PATH = ("app", "zip")
    HELP = 'Zip the package of an app: "haylen.json", "content" and the manifest and "content" of every plugin wherever it comes from, with "source" and the Lua modules of every plugin for an app that runs Lua, its shaders compiled and its assets prepared by the profiles of "textures", which a player or the web runtime runs as it is.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        Arguments.add_profile(parser)
        parser.add_argument("-o", "--output", default="app.zip", help='The zip file to write, "app.zip" in the current folder by default.')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        layout = AppPackage.read(session.context, Arguments.app_folder(arguments), arguments.profile)
        PackageAssets(session.context, session.pipeline.content_tool(), session.pipeline.model_tool()).update(layout)
        output = Path(arguments.output).expanduser().resolve()
        layout.zip(output)
        session.terminal.success(f"Zipped the package of `{Repository.shown(layout.folder)}` into `{Repository.shown(output)}`.")
        return {"output": str(output), "fileCount": len(layout.files())}
