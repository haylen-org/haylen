import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.content.model_conversion import ModelConversion
from haylen.core.repository import Repository


class AppExportCommand(Command):
    PATH = ("app", "export")
    HELP = "Write a GLB or glTF file of an app in another format through Blender run without a window, such as USDZ for the previews of augmented reality or OBJ, STL and PLY for 3D printing."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file to export, a file of the content of the app such as "models/ship.glb", or the path of a file.')
        parser.add_argument("--format", required=True, choices=ModelConversion.EXPORTED, help="The format to write.")
        parser.add_argument("--output", required=True, help='The file to write, such as "exports/ship.usdz".')
        parser.add_argument(
            "--scale", type=float, default=1.0, help="The units of the file for each meter of the model, 1 by default, such as 1000 for an STL file in millimeters, which programs of 3D printing read."
        )

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        given = Path(arguments.model).expanduser()
        source = given if given.is_file() else folder / "content" / given
        output = Path(arguments.output).expanduser()
        written = ModelConversion(session.context).export_model(source, arguments.format, output, arguments.scale)
        session.terminal.success(f"Wrote `{Repository.shown(written)}`.")
        return {"source": str(source.resolve()), "format": arguments.format, "output": str(written.resolve())}
