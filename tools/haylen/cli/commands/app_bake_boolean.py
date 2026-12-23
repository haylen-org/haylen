import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.boolean_bake import BooleanBake
from haylen.content.model_tool import ModelTool


class AppBakeBooleanCommand(Command):
    PATH = ("app", "bake", "boolean")
    HELP = "Join, cut or intersect the meshes of two nodes of a glTF file of an app, which writes the result into the first one."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/house.glb".')
        parser.add_argument("--node", required=True, help='The name of the node that takes the result, such as "Wall".')
        parser.add_argument("--with", required=True, dest="other", metavar="WITH", help='The name of the node that combines with it, such as "Door".')
        parser.add_argument(
            "--operation", choices=BooleanBake.OPERATIONS, default="union", help='Whether to join both meshes, to cut the second one out of the first or to keep what both share, "union" by default.'
        )
        parser.add_argument("--output", help="The file of the content that takes the result, the model itself by default.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        baker = BooleanBake(ModelTool.locate(session.context, session.registry))
        report = baker.bake(folder, arguments.model, arguments.node, arguments.other, arguments.operation, arguments.output)
        return {"model": arguments.model, "node": arguments.node, "with": arguments.other, "output": arguments.output or arguments.model, "report": ContentArguments.report(session, report)}
