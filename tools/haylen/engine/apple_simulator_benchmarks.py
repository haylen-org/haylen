import functools
from collections.abc import Sequence
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.toolchains.apple_sdk import AppleSdk
from haylen.toolchains.apple_simulators import AppleSimulators


class AppleSimulatorBenchmarks:
    """Builds a benchmark for the iOS simulator of the architecture of this Mac in Release, in a tree of its own, and runs it as a program inside the simulator that `--device` names, a booted one or the first iPhone, through simctl. The program reads the package of the Lua benchmark and writes its rows at their paths on this Mac, whose files the simulators share."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, suite: str, api: str | None, every_api: bool, options: Sequence[str], requested: str | None) -> dict[str, object]:
        if Host.system() != "macos":
            raise UnsupportedTargetError(f'The benchmarks of "ios-simulator" build only on macOS, and this machine runs "{Host.system()}".')
        architecture = "arm64" if Host.architecture() == "arm64" else "x86_64"
        tree = EngineTree(self.context, "ios-simulator-benchmarks-release")
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, "-G", "Ninja", *AppleSdk.cmake_options("ios-simulator", architecture), *EngineTree.ONLY_BENCHMARKS))
        target = BenchmarkRuns.target(suite)
        tree.build([target], BenchmarkRuns.CONFIGURATION)
        apis = BenchmarkRuns.graphics_apis(tree, api, every_api)

        with AppleSimulators(self.context).booted("iOS", requested) as simulator:
            runs = BenchmarkRuns(self.context, suite, f'in the simulator "{simulator["name"]}"')
            result = runs.run(apis, tree.folder / "benchmark-results", functools.partial(self.launch, simulator["udid"], tree.folder / "bin" / target, suite, options))
        return {**result, "target": "ios-simulator", "device": simulator["name"]}

    def launch(self, simulator: str, executable: Path, suite: str, options: Sequence[str], api: str | None, results: Path) -> int:
        """Spawns the program inside the simulator, which takes the file of its results through the prefix of simctl."""
        package = [BenchmarkRuns.LUA_PACKAGE] if suite == "lua" else []
        command = ["xcrun", "simctl", "spawn", simulator, executable, *package, *BenchmarkRuns.arguments(api, options)]
        environment = {**self.context.environment, f"SIMCTL_CHILD_{BenchmarkResults.VARIABLE}": str(results)}
        return self.context.process.stream(command, env=environment, seconds=BenchmarkRuns.RUN_SECONDS)
