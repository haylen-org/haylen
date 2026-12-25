import functools
from collections.abc import Sequence
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_benchmarks import AndroidBenchmarks
from haylen.engine.apple_device_benchmarks import AppleDeviceBenchmarks
from haylen.engine.apple_simulator_benchmarks import AppleSimulatorBenchmarks
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.engine.device_farm_benchmarks import DeviceFarmBenchmarks


class Benchmarks:
    """Builds a benchmark of the engine in Release and runs it: on this machine by default, the sprite benchmark in a window of the player and the others on the headless platform, or on an Android device or emulator, an iOS or tvOS simulator, an iOS or tvOS device or the phones of AWS Device Farm. The benchmarks that draw run on the null device of the headless platform, on the graphics API that `api` names, or once on every API of the build with `every_api`, and every run shows the same report of the rows that the benchmark wrote into its file of results."""

    DEVICES = ("android", "ios-simulator", "ios", "tvos-simulator", "tvos")
    TARGETS = (Host.system(), *DEVICES)

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, suite: str, api: str | None, every_api: bool, options: Sequence[str], target: str, device: str | None, device_farm: Sequence[str]) -> dict[str, object]:
        BenchmarkRuns.check(suite, api, every_api, options, target not in Benchmarks.DEVICES)
        if device_farm:
            return DeviceFarmBenchmarks(self.context).run(target, suite, api, every_api, options, device_farm)
        if target == "android":
            return AndroidBenchmarks(self.context).run(suite, api, every_api, options, device)
        if target in ("ios-simulator", "tvos-simulator"):
            return AppleSimulatorBenchmarks(self.context).run(target, suite, api, every_api, options, device)
        if target in ("ios", "tvos"):
            return AppleDeviceBenchmarks(self.context).run(target, suite, api, every_api, options, device)

        tree = EngineTree(self.context, EngineTree.host_name(BenchmarkRuns.CONFIGURATION))
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, *EngineTree.host_options()))
        target_name = BenchmarkRuns.target(suite)
        tree.build([target_name], BenchmarkRuns.CONFIGURATION)
        # The sprite benchmark is an app of `haylen_add_app`, whose executable lies in a folder of its own with its package next to it.
        executable = tree.folder / "bin" / target_name / Host.executable(target_name) if target_name == BenchmarkRuns.SPRITES else tree.binary(target_name)
        apis = BenchmarkRuns.graphics_apis(tree, api, every_api)
        runs = BenchmarkRuns(self.context, suite, "on this machine")
        result = runs.run(apis, tree.folder / "benchmark-results", functools.partial(self.launch, executable, suite, options))
        return {**result, "target": Host.system()}

    def launch(self, executable: Path, suite: str, options: Sequence[str], api: str | None, results: Path) -> int:
        """Runs the benchmark on this machine with the file of its results in its environment."""
        package = [BenchmarkRuns.LUA_PACKAGE] if suite == "lua" else []
        command = [executable, *package, *BenchmarkRuns.arguments(api, options)]
        environment = {**self.context.environment, BenchmarkResults.VARIABLE: str(results)}
        return self.context.process.stream(command, env=environment, seconds=BenchmarkRuns.RUN_SECONDS)
