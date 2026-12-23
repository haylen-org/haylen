import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.content_arguments import ContentArguments
from haylen.content.lightmap_bake import LightmapBake
from haylen.content.model_tool import ModelTool


class AppBakeLightmapsCommand(Command):
    PATH = ("app", "bake", "lightmaps")
    HELP = "Bake the light of the scene of a glTF file of an app into lightmaps, for the meshes that stand still."

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_app(parser)
        parser.add_argument("--model", required=True, help='The glTF file in the content of the app, such as "models/house.glb".')
        parser.add_argument("--output", help='The file beside the model to write, "models/house-lit.glb" for that model by default.')
        parser.add_argument("--sky", help='The panorama of the content that lights the scene, such as "skies/noon.hdr", the image-based light of the model by default.')
        parser.add_argument("--sky-color", help='The color of a plain sky that lights the scene, such as "#87B5E0".')
        parser.add_argument(
            "--moving", action="append", default=[], metavar="NODE", help="The name of a node that the app moves, which takes no lightmap and throws no baked shadow. The option repeats."
        )
        parser.add_argument("--real-time", action="append", default=[], metavar="NODE", help="The name of the node of a light that stays out of the lightmaps. The option repeats.")
        parser.add_argument(
            "--mixed",
            action="append",
            default=[],
            metavar="NODE",
            help="The name of the node of a light that lights in real time while its bounces and the shadows of what stands still are baked. The option repeats.",
        )
        parser.add_argument("--directional", action="store_true", help="Bake where the light comes from too, so the normal maps of the materials show in the baked light.")
        parser.add_argument("--bicubic", action="store_true", help="Blend the texels of the lightmaps by a cubic curve, which hides their steps up close.")
        parser.add_argument("--light-probes", action="store_true", help="Bake light probes too, which light what moves through the scene.")
        parser.add_argument("--reflection-probes", action="store_true", help="Bake reflection probes too, which smooth surfaces mirror.")
        parser.add_argument(
            "--room", action="append", default=[], metavar="NODE", help="The name of the node of a room that takes probes of its own, in place of one box around the whole scene. The option repeats."
        )
        parser.add_argument("--probe-spacing", type=float, help="The most meters between two light probes, 1.5 by default.")
        parser.add_argument("--probe-resolution", type=int, help="The side of a face of a reflection probe in pixels, a power of 2 from 16 to 512, 128 by default.")
        parser.add_argument("--density", type=float, help="The texels for each meter of a surface, 16 by default.")
        parser.add_argument("--size", type=int, help="The longest side of a lightmap in texels, from 64 to 8192, 2048 by default.")
        parser.add_argument("--samples", type=int, help="The paths of light of each texel, from 64 to 65536, 256 by default.")
        parser.add_argument("--bounces", type=int, help="The most surfaces that light bounces off, from 0 to 64, 8 by default.")
        parser.add_argument("--light-radius", type=float, help="The radius of the point and spot lights in meters, which softens their shadows, 0.05 by default.")
        parser.add_argument("--sky-intensity", type=float, help="The factor of the light of the sky, 1 by default.")
        parser.add_argument("--threads", type=int, help="The threads that the bake runs on, every processor of this machine by default. The lightmaps are the same for any count.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        folder = Arguments.app_folder(arguments)
        names = {"--moving": arguments.moving, "--real-time": arguments.real_time, "--mixed": arguments.mixed, "--room": arguments.room}
        flags = [option for option in LightmapBake.FLAGS if AppBakeLightmapsCommand.value(arguments, option)]
        numbers = {option: AppBakeLightmapsCommand.value(arguments, option) for option in LightmapBake.NUMBERS}
        baker = LightmapBake(ModelTool.locate(session.context, session.registry))
        report = baker.bake(folder, arguments.model, arguments.output, sky=arguments.sky, sky_color=arguments.sky_color, names=names, numbers=numbers, flags=flags)
        return {"model": arguments.model, "output": LightmapBake.output_of(arguments.model, arguments.output), "report": ContentArguments.report(session, report)}

    @staticmethod
    def value(arguments: argparse.Namespace, option: str) -> float | bool | None:
        """Returns what the command line gives an option of the tool that has the same name."""
        return getattr(arguments, option.removeprefix("--").replace("-", "_"))
