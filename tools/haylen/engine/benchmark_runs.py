from collections.abc import Callable, Sequence
from pathlib import Path
from typing import ClassVar

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.engine.benchmark_results import BenchmarkResults


class BenchmarkRuns:
    """The suites of the benchmarks of the engine with their targets, and the runs of one suite on each graphics API that it draws through, wherever they run: each run writes its rows into a file of results, which the command reads into one report with the result of every API, so a machine, a simulator and a phone show the same report."""

    CPU: ClassVar[dict[str, str]] = {
        "core": "haylen-core-benchmark",
        "algorithms": "haylen-algorithm-benchmark",
        "procedural": "haylen-procedural-benchmark",
        "navigation3d": "haylen-navigation3d-benchmark",
        "physics2d": "haylen-physics2d-benchmark",
        "physics3d": "haylen-physics3d-benchmark",
        "ui": "haylen-ui-benchmark",
        "render2d": "haylen-render2d-benchmark",
        "render3d": "haylen-render3d-benchmark",
        "particles2d": "haylen-particles2d-benchmark",
        "particles3d": "haylen-particles3d-benchmark",
        "content": "haylen-content-benchmark",
        "models3d": "haylen-models3d-benchmark",
        "nodes2d": "haylen-nodes2d-benchmark",
        "nodes3d": "haylen-nodes3d-benchmark",
        "animation2d": "haylen-animation2d-benchmark",
        "animation3d": "haylen-animation3d-benchmark",
        "terrain3d": "haylen-terrain3d-benchmark",
        "text": "haylen-text-benchmark",
        "net": "haylen-net-benchmark",
    }
    SPRITES = "haylen-sprites2d-benchmark"
    LUA = "haylen-lua-benchmark"
    SUITES = ("sprites2d", *CPU, "lua")
    DRAWING = frozenset({"sprites2d", "physics2d", "ui", "render2d", "render3d", "particles2d", "nodes2d", "animation2d"})
    # The suites that run only on a desktop: the sprite benchmark, an app with a window of the player, and the content benchmark, which builds releases with the writing side of the content tool.
    DESKTOP_ONLY = frozenset({"sprites2d", "content"})
    # The suites whose programs take options of their own, which the command hands on from the words after `--`.
    TAKING_OPTIONS = frozenset({"physics2d"})
    # The package of the Lua benchmark, which its program takes as its argument.
    LUA_PACKAGE = Repository.ENGINE / "lua" / "bench" / "script-benchmark"
    # The exit status of a benchmark whose device cannot start where it runs, `BenchmarkGpu::kUnavailable`.
    UNAVAILABLE = 3
    CONFIGURATION = "Release"
    # The bound of one benchmark on one graphics API, which ends far sooner.
    RUN_SECONDS = 3600
    RESULT_COLUMNS = (Terminal.Column("Graphics API"), Terminal.Column("Result"))
    # What the results name the run without a graphics API: the null device of the headless platform, or the first API of the window that starts.
    DEFAULT_API = "Default"

    def __init__(self, context: ToolingContext, suite: str, where: str) -> None:
        self.context = context
        self.suite = suite
        self.where = where

    @staticmethod
    def check(suite: str, api: str | None, every_api: bool, options: Sequence[str], desktop: bool) -> None:
        """Stops a suite that the place does not run, a graphics API for a suite that draws nothing and options for a suite that takes none of its own."""
        if not desktop and suite in BenchmarkRuns.DESKTOP_ONLY:
            raise UnsupportedTargetError(f'The "{suite}" benchmark runs only on a desktop. Run it without "--target", or pick another suite with "--suite".')
        if (api or every_api) and suite not in BenchmarkRuns.DRAWING:
            names = ", ".join(f'"{name}"' for name in sorted(BenchmarkRuns.DRAWING))
            raise UnsupportedTargetError(f'The "{suite}" benchmark draws nothing, so it takes neither "--gpu" nor "--graphics-api". The benchmarks that draw are {names}.')
        if options and suite not in BenchmarkRuns.TAKING_OPTIONS:
            names = ", ".join(f'"{name}"' for name in sorted(BenchmarkRuns.TAKING_OPTIONS))
            raise UnsupportedTargetError(f'The "{suite}" benchmark takes no options after "--". The benchmarks that take them are {names}.')

    @staticmethod
    def target(suite: str) -> str:
        return BenchmarkRuns.LUA if suite == "lua" else BenchmarkRuns.CPU.get(suite, BenchmarkRuns.SPRITES)

    @staticmethod
    def arguments(api: str | None, options: Sequence[str]) -> list[str]:
        """The arguments of a benchmark: the graphics API that it draws through, or none for the null device or the first API that starts, and the options of its own."""
        return [*(["--graphics-api", api] if api else []), *options]

    @staticmethod
    def device_arguments(suite: str, api: str | None, options: Sequence[str]) -> list[str]:
        """The arguments of a benchmark on a device, where the package of the Lua benchmark lies in the folder of the benchmark under its own name."""
        package = [BenchmarkRuns.LUA_PACKAGE.name] if suite == "lua" else []
        return [*package, *BenchmarkRuns.arguments(api, options)]

    @staticmethod
    def graphics_apis(tree: EngineTree, api: str | None, every_api: bool) -> list[str | None]:
        """The APIs that a benchmark runs on: the one that `api` names, every API that the tree compiled with `every_api`, or else none, which leaves the headless benchmarks on the null device and the window of the sprite benchmark on the first API that starts."""
        if api:
            return [api]
        if not every_api:
            return [None]
        compiled = tree.tree.cache_value("HAYLEN_GRAPHICS_APIS")
        if not compiled:
            raise BuildError(f'The CMake cache of `{Repository.shown(tree.folder)}` names no "HAYLEN_GRAPHICS_APIS". Run "haylen engine bench" again, which configures the tree again.')
        return list(compiled.split(";"))

    def run(self, apis: list[str | None], folder: Path, launch: Callable[[str | None, Path], int]) -> dict[str, object]:
        """Runs the suite once per API through `launch`, which writes the rows of the run into the file it takes and returns the exit status of the benchmark, stops at the first run that fails and reports the runs."""
        Folders.remove(folder)
        folder.mkdir(parents=True)
        statuses: list[tuple[str | None, int, Path]] = []
        for api in apis:
            name = api or BenchmarkRuns.DEFAULT_API
            self.context.terminal.step(f'Running the "{self.suite}" benchmark on "{api}" {self.where}' if api else f'Running the "{self.suite}" benchmark {self.where}')
            results = folder / f"{name}.jsonl"
            code = launch(api, results)
            self.check_status(code)
            statuses.append((api, code, results))
        return self.report(statuses)

    def report(self, statuses: list[tuple[str | None, int, Path]]) -> dict[str, object]:
        """Shows the rows of every run, each the API it drew through, the exit status of the benchmark and the file of its rows, with the result of each API, where an API whose device cannot start where the benchmark ran is no failure, since the benchmark explains it."""
        started: list[str | None] = []
        results: list[tuple[str | Terminal.Cell, ...]] = []
        runs: list[tuple[str, list[dict[str, object]]]] = []
        for api, code, path in statuses:
            name = api or BenchmarkRuns.DEFAULT_API
            self.check_status(code)
            if code == BenchmarkRuns.UNAVAILABLE:
                results.append((name, Terminal.Cell("Cannot start here", Terminal.Sign.IDLE)))
                continue
            started.append(api)
            results.append((name, Terminal.Cell("Ran", Terminal.Sign.PASSED)))
            runs.append((f'Rows on "{name}"', BenchmarkResults.read(path)))

        BenchmarkResults.show(self.context.terminal, runs)
        self.context.terminal.group(f'Results of the "{self.suite}" benchmark {self.where}', len(results))
        self.context.terminal.table(BenchmarkRuns.RESULT_COLUMNS, results)
        if not started:
            raise BuildError(f'No device that the "{self.suite}" benchmark asked for starts {self.where}.')
        return {"suite": self.suite, "graphicsApis": started, "results": [{"graphicsApi": api, "rows": rows} for api, (_, rows) in zip(started, runs, strict=True)]}

    def check_status(self, code: int) -> None:
        if code not in (0, BenchmarkRuns.UNAVAILABLE):
            raise BuildError(f'The "{self.suite}" benchmark failed with exit code {code} {self.where}, and its output above shows why.')
