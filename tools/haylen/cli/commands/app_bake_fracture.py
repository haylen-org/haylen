import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.content_tool import ContentTool
from haylen.content.fracture_bake import FractureBake


class AppBakeFractureCommand(Command):
    PATH = ("app", "bake", "fracture")
    HELP = "Split the mesh of a node of a glTF file of an app into the pieces it breaks into, which the file keeps in a scene of their own."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/statue.glb".')
        parser.add_argument("--node", required=True, help='The name of the node to break, such as "Statue".')
        parser.add_argument("--output", help="The file of the content that takes the result, the model itself by default.")
        parser.add_argument("--pieces", type=int, help="The pieces to split the node into, from 2 to 256, 12 by default.")
        parser.add_argument("--seed", type=int, help="The seed of the points of the pieces, 1 by default. Another seed splits the node another way.")
        parser.add_argument("--min-piece-millimeters", type=int, help="The thinnest piece in millimeters, 50 by default.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        baker = FractureBake(ContentTool.locate(session.context, session.registry))
        report = baker.bake(folder, arguments.model, arguments.node, arguments.output, arguments.pieces, arguments.seed, arguments.min_piece_millimeters)
        return {"model": arguments.model, "node": arguments.node, "output": arguments.output or arguments.model, "report": ContentArguments.report(session, report)}
