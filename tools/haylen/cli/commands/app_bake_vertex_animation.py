import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.model_tool import ModelTool
from haylen.content.vertex_animation_bake import VertexAnimationBake


class AppBakeVertexAnimationCommand(Command):
    PATH = ("app", "bake", "vertex-animation")
    HELP = "Bake the clips of a glTF file of an app into a vertex animation, which shows a crowd of the model without a skeleton."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/fan.glb".')
        parser.add_argument("--output", help='The ".vertexanimation" file of the content to write, beside the model and named after it by default.')
        parser.add_argument("--node", help="The name of the node to bake with everything under it, the whole model by default.")
        parser.add_argument("--clips", help='The names of the clips to bake apart by commas, such as "idle,cheer", every clip by default.')
        parser.add_argument("--held-clips", help="The names of the clips that hold their last frame instead of looping.")
        parser.add_argument("--frames-per-second", type=float, help="The frames that each second of a clip keeps, from 1 to 240, 30 by default.")
        parser.add_argument("--levels", type=int, help="The levels of detail to add to the mesh, from 0 to 8, none by default.")
        parser.add_argument("--tangents", action="store_true", help="Bake the tangents too, for a surface that reads normal maps.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        baker = VertexAnimationBake(ModelTool.locate(session.context, session.registry))
        report = baker.bake(folder, arguments.model, arguments.output, arguments.node, arguments.clips, arguments.held_clips, arguments.frames_per_second, arguments.levels, arguments.tangents)
        return {"model": arguments.model, "output": VertexAnimationBake.output_of(arguments.model, arguments.output), "report": ContentArguments.report(session, report)}
