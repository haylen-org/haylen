import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.impostor_bake import ImpostorBake
from haylen.content.model_tool import ModelTool


class AppBakeImpostorsCommand(Command):
    PATH = ("app", "bake", "impostors")
    HELP = "Bake a glTF file of an app into its impostor, which shows the model from far away on two triangles."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/tree.glb".')
        parser.add_argument("--output", help='The ".glb" file of the content to write, "models/tree-impostor.glb" for that model by default.')
        parser.add_argument("--node", help="The name of the node to bake with everything under it, the whole model by default.")
        parser.add_argument("--views", type=int, help="The views along each side of their square grid, from 2 to 64, 12 by default.")
        parser.add_argument("--view-size", type=int, help="The pixels along each side of a view, from 16 to 1024, 128 by default.")
        parser.add_argument("--hemisphere", action="store_true", help="Bake the views from above the horizon alone, for a model that no camera sees from below.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        baker = ImpostorBake(ModelTool.locate(session.context, session.registry))
        report = baker.bake(folder, arguments.model, arguments.output, arguments.node, arguments.views, arguments.view_size, arguments.hemisphere)
        return {"model": arguments.model, "output": ImpostorBake.output_of(arguments.model, arguments.output), "report": ContentArguments.report(session, report)}
