import argparse
from collections.abc import Mapping

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.engine.benchmarks import Benchmarks
from haylen.model.graphics_api import GraphicsApi


class EngineBenchCommand(Command):
    PATH = ("engine", "bench")
    HELP = 'Build a benchmark of the engine in Release and run it on this machine, on an Android device or emulator, on an iOS or tvOS simulator or device, or on the phones of AWS Device Farm, and show the rows it measured. The words after "--" are the options of the "physics2d" benchmark, such as "--threads 1,4".'
    LAUNCH_ARGUMENTS = True

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--suite",
            default="sprites2d",
            choices=BenchmarkRuns.SUITES,
            help="The sprite benchmark on the GPU, the core, algorithm, procedural, physics, UI, render, particle, content, model, node, animation, 3D animation, terrain, text or network benchmark, or the Lua benchmark. The sprite and content benchmarks run only on a desktop.",
        )
        parser.add_argument(
            "--graphics-api",
            choices=GraphicsApi.NAMES,
            help='A graphics API, such as "vulkan", which a benchmark that draws draws through instead of the null device of the headless platform or the first API of the window.',
        )
        parser.add_argument("--gpu", action="store_true", help="Run a benchmark that draws once on every graphics API that the build compiled, past the ones that cannot start where it runs.")
        parser.add_argument(
            "--target",
            default=Benchmarks.TARGETS[0],
            choices=Benchmarks.TARGETS,
            help="Where the benchmark runs: this machine by default, an Android device or emulator, an iOS or tvOS simulator, or an iOS or tvOS device.",
        )
        parser.add_argument(
            "--device",
            help='The Android device of "--target android", the only one connected or an emulator that it starts by default, the simulator of "--target ios-simulator" or "tvos-simulator", a booted one or the first by default, or the device of "--target ios" or "tvos". The command "haylen devices" lists them.',
        )
        Arguments.add_device_farm(parser, "the benchmark", '"--target android" or "ios"')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        if arguments.device_farm and arguments.device:
            raise InvalidOptionError('Device Farm picks its devices by the names of "--device-farm", so it takes no "--device".')
        if arguments.device and arguments.target not in Benchmarks.DEVICES:
            raise InvalidOptionError('The option "--device" picks the device of "--target android", "ios-simulator", "ios", "tvos-simulator" or "tvos".')
        benchmarks = Benchmarks(session.context)
        return benchmarks.run(arguments.suite, arguments.graphics_api, arguments.gpu, arguments.launch_arguments, arguments.target, arguments.device, arguments.device_farm)
