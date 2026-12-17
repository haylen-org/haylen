import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.collision_bake import CollisionBake
from haylen.content.content_tool import ContentTool


class AppBakeCollisionCommand(Command):
    PATH = ("app", "bake", "collision")
    HELP = 'Split the triangle meshes of the colliders of the bodies that move in a glTF file of an app into convex hulls, which the file keeps through "KHR_physics_rigid_bodies".'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/robot.glb".')
        parser.add_argument("--output", help="The file of the content that takes the result, the model itself by default.")
        parser.add_argument("--max-hulls", type=int, help="The most convex hulls of one collider, 64 by default.")
        parser.add_argument("--resolution", type=int, help="The voxels that the mesh fills to find the hulls, 400000 by default. More find finer hulls and take longer.")
        parser.add_argument("--max-vertices", type=int, help="The most points of one hull, 64 by default.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        baker = CollisionBake(ContentTool.locate(session.context, session.registry))
        report = baker.bake(folder, arguments.model, arguments.output, arguments.max_hulls, arguments.resolution, arguments.max_vertices)
        return {"model": arguments.model, "output": arguments.output or arguments.model, "report": ContentArguments.report(session, report)}
