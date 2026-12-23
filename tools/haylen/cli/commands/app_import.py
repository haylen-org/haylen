import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.content.model_conversion import ModelConversion
from haylen.content.model_metadata import ModelMetadata
from haylen.core.repository import Repository


class AppImportCommand(Command):
    PATH = ("app", "import")
    HELP = "Convert a model of another format than glTF, such as FBX, OBJ, STL, PLY, USD, Alembic, a Blender file or BVH, into a GLB file of the content of an app through Blender run without a window, so the app builds on machines without Blender."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The model file to convert, such as "art/ship.fbx".')
        parser.add_argument(
            "--output",
            help='The GLB file of the content that takes the result, such as "models/ship.glb", or "models/<name>.glb" by default.',
        )
        parser.add_argument(
            "--scale",
            type=float,
            default=1.0,
            help="The meters of one unit of the model, for the formats without a unit, such as 0.01 for an OBJ file in centimeters, and a factor for the others, 1 by default.",
        )
        parser.add_argument("--source", help="Where the model came from, such as the address of its page, which the metadata of the GLB file keeps. It is the name of the model file by default.")
        parser.add_argument("--license", help='The license of the model, such as "CC-BY-4.0", which the metadata keeps.')
        parser.add_argument("--author", help="Who made the model, which the metadata keeps.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        source = Path(arguments.model).expanduser()
        metadata = ModelMetadata(path=source.name, source=arguments.source, license=arguments.license, author=arguments.author)
        written = ModelConversion(session.context).import_model(folder, source, arguments.output, arguments.scale, metadata)
        session.terminal.success(f"Wrote `{Repository.shown(written)}`.")
        return {"source": str(source.resolve()), "output": written.relative_to(folder / "content").as_posix()}
