import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.model_tool import ModelTool
from haylen.content.navmesh_bake import NavmeshBake


class AppBakeNavmeshCommand(Command):
    PATH = ("app", "bake", "navmesh")
    HELP = "Bake the ground of the scene of a glTF file of an app into a navigation mesh, over which agents find their way."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/harbor.glb".')
        parser.add_argument("--output", help='The ".navmesh3d" file of the content to write, beside the model and named after it by default.')
        parser.add_argument("--agent-radius", type=float, help="The radius of the agent in meters, which the mesh keeps from walls and ledges, 0.6 by default.")
        parser.add_argument("--agent-height", type=float, help="The height that the agent needs above the ground in meters, 2 by default.")
        parser.add_argument("--agent-max-climb", type=float, help="The highest step that the agent climbs in meters, 0.9 by default.")
        parser.add_argument("--agent-max-slope", type=float, help="The steepest slope that the agent walks in radians, 0.785398 by default.")
        parser.add_argument(
            "--area",
            action="append",
            default=[],
            metavar="NODE=AREA",
            help='The area of a node with everything under it, such as "Lake=water", or "Roof=none" for ground that nobody walks. The option repeats.',
        )
        parser.add_argument(
            "--moving", action="append", default=[], metavar="NODE", help="The name of a node that the app moves, which stays out of the mesh with everything under it. The option repeats."
        )
        parser.add_argument("--obstacles", action="store_true", help="Let obstacles carve the mesh while the app runs.")
        parser.add_argument("--max-obstacles", type=int, help="How many obstacles the mesh holds at once, from 1 to 65536, 256 by default.")
        parser.add_argument(
            "--bounds", type=float, nargs=6, metavar="METERS", help="The smallest and the largest corner of the box to bake, six numbers such as -20 0 -20 20 3 20, the whole scene by default."
        )
        parser.add_argument("--cell-size", type=float, help="The side of a voxel on the ground in meters, from 0.01 to 100, 0.3 by default. Smaller voxels follow the model closer and bake slower.")
        parser.add_argument("--cell-height", type=float, help="The height of a voxel in meters, from 0.01 to 100, 0.2 by default.")
        parser.add_argument("--tile-size", type=float, help="The side of a tile on the ground in meters, 32 by default.")
        parser.add_argument("--partition", choices=("watershed", "monotone", "layers"), help='How the ground of a tile splits into regions, "watershed" by default.')
        parser.add_argument("--region-min-area", type=float, help="The smallest island of ground that stays, in square meters, 6 by default.")
        parser.add_argument("--region-merge-area", type=float, help="Regions smaller than this many square meters merge into larger neighbors, 36 by default.")
        parser.add_argument("--edge-max-length", type=float, help="The longest edge of a polygon along a wall in meters, 12 by default and 0 for no limit.")
        parser.add_argument("--edge-max-error", type=float, help="How far the outline of a polygon may stray from the voxels in meters, 0.4 by default.")
        parser.add_argument("--polygon-max-vertices", type=int, help="The most corners of a polygon, from 3 to 6, 6 by default.")
        parser.add_argument("--detail-sample-distance", type=float, help="The spacing of the samples that follow the height of the ground in meters, 1.8 by default.")
        parser.add_argument("--detail-sample-max-error", type=float, help="How far the detail of the ground may stray from the voxels in height in meters, 0.2 by default.")
        parser.add_argument("--no-filter-low-obstacles", action="store_true", help="Let obstacles lower than the climb, such as curbs, stop the agent.")
        parser.add_argument("--no-filter-ledges", action="store_true", help="Keep the ground at ledges higher than the climb.")
        parser.add_argument("--no-filter-low-ceilings", action="store_true", help="Keep the ground under ceilings lower than the agent.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        numbers = {option: AppBakeNavmeshCommand.value(arguments, option) for option in NavmeshBake.NUMBERS}
        flags = [option for option in NavmeshBake.FLAGS if AppBakeNavmeshCommand.value(arguments, option)]
        baker = NavmeshBake(ModelTool.locate(session.context, session.registry))
        report = baker.bake(
            folder,
            arguments.model,
            arguments.output,
            moving=arguments.moving,
            areas=arguments.area,
            partition=arguments.partition,
            bounds=arguments.bounds,
            numbers=numbers,
            flags=flags,
        )
        return {"model": arguments.model, "output": NavmeshBake.output_of(arguments.model, arguments.output), "report": ContentArguments.report(session, report)}

    @staticmethod
    def value(arguments: argparse.Namespace, option: str) -> float | bool | None:
        """Returns what the command line gives an option of the tool that has the same name."""
        return getattr(arguments, option.removeprefix("--").replace("-", "_"))
