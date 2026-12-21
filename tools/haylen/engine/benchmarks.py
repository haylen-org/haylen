from typing import ClassVar

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext


class Benchmarks:
    """Builds a benchmark of the engine in Release in the tree of this machine and runs it here: the sprite benchmark in a window of the player, the benchmarks of the core, algorithms, procedural generation, physics, the UI, rendering, particles, content, glTF models, nodes, animation, 3D animation, terrains, text documents and the sessions of the network on the CPU, and the Lua sprite benchmark. The benchmarks that draw run on the null device of the headless platform, on the graphics API that `api` names, or once on every API of the build with `every_api`."""

    CPU: ClassVar[dict[str, str]] = {
        "core": "haylen-core-benchmark",
        "algorithms": "haylen-algorithm-benchmark",
        "procedural": "haylen-procedural-benchmark",
        "physics": "haylen-physics-benchmark",
        "ui": "haylen-ui-benchmark",
        "render": "haylen-render-benchmark",
        "particles": "haylen-particle-benchmark",
        "content": "haylen-content-benchmark",
        "models": "haylen-model-benchmark",
        "nodes": "haylen-node-benchmark",
        "animation": "haylen-animation-benchmark",
        "animation3d": "haylen-animation3d-benchmark",
        "terrain": "haylen-terrain-benchmark",
        "text": "haylen-text-benchmark",
        "net": "haylen-net-benchmark",
    }
    SPRITES = "haylen-sprite-benchmark"
    LUA = "haylen-lua-benchmark"
    SUITES = ("sprites", *CPU, "lua")
    DRAWING = frozenset({"sprites", "physics", "ui", "render", "particles", "nodes", "animation"})
    # The exit status of a benchmark whose device cannot start on this machine, `BenchmarkGpu::kUnavailable`.
    UNAVAILABLE = 3
    CONFIGURATION = "Release"
    # The bound of one benchmark on one graphics API, which ends far sooner.
    RUN_SECONDS = 3600
    RESULT_COLUMNS = (Terminal.Column("Graphics API"), Terminal.Column("Result"))
    # What the results name the run without a graphics API: the null device of the headless platform, or the first API of the window that starts.
    DEFAULT_API = "Default"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, suite: str, api: str | None, every_api: bool) -> dict[str, object]:
        if (api or every_api) and suite not in Benchmarks.DRAWING:
            names = ", ".join(f'"{name}"' for name in sorted(Benchmarks.DRAWING))
            raise UnsupportedTargetError(f'The "{suite}" benchmark draws nothing, so it takes neither "--gpu" nor "--graphics-api". The benchmarks that draw are {names}.')

        tree = EngineTree(self.context, EngineTree.host_name(Benchmarks.CONFIGURATION))
        tree.ensure(tree.command(Benchmarks.CONFIGURATION, *EngineTree.host_options()))
        if suite == "lua":
            tree.build([Benchmarks.LUA], Benchmarks.CONFIGURATION)
            self.context.terminal.step('Running the "lua" benchmark')
            self.context.process.run([tree.binary(Benchmarks.LUA), Repository.ENGINE / "bench" / "lua-benchmark"], stream=True)
            return {"suite": suite, "graphicsApis": []}

        target = Benchmarks.CPU.get(suite, Benchmarks.SPRITES)
        tree.build([target], Benchmarks.CONFIGURATION)
        # The sprite benchmark is an app of `haylen_add_app`, whose executable lies in a folder of its own with its package next to it.
        executable = tree.folder / "bin" / target / Host.executable(target) if target == Benchmarks.SPRITES else tree.binary(target)
        apis = self.graphics_apis(tree, api, every_api)
        started = self.run_on(suite, executable, apis)
        return {"suite": suite, "graphicsApis": started}

    def graphics_apis(self, tree: EngineTree, api: str | None, every_api: bool) -> list[str | None]:
        """The APIs that a benchmark runs on: the one that `api` names, every API that the tree compiled with `every_api`, or else none, which leaves the headless benchmarks on the null device and the window of the sprite benchmark on the first API that starts."""
        if api:
            return [api]
        if not every_api:
            return [None]
        compiled = tree.tree.cache_value("HAYLEN_GRAPHICS_APIS")
        if not compiled:
            raise BuildError(f'The CMake cache of `{Repository.shown(tree.folder)}` names no "HAYLEN_GRAPHICS_APIS". Configure the tree again with "haylen engine configure --config Release".')
        return list(compiled.split(";"))

    def run_on(self, suite: str, executable: object, apis: list[str | None]) -> list[str | None]:
        """Runs a benchmark once per API, each printing its own table, goes past an API whose device cannot start on this machine, which the benchmark explains, and sums up which APIs it ran on."""
        started: list[str | None] = []
        results: list[tuple[str | Terminal.Cell, ...]] = []
        for api in apis:
            self.context.terminal.step(f'Running the "{suite}" benchmark on "{api}"' if api else f'Running the "{suite}" benchmark')
            command = [str(executable), *(["--graphics-api", api] if api else [])]
            code = self.context.process.stream(command, seconds=Benchmarks.RUN_SECONDS)
            if code == Benchmarks.UNAVAILABLE:
                results.append((api or Benchmarks.DEFAULT_API, Terminal.Cell("Cannot start on this machine", Terminal.Sign.IDLE)))
                continue
            if code != 0:
                raise BuildError(f'The "{suite}" benchmark failed with exit code {code}, and its output above shows why.')
            started.append(api)
            results.append((api or Benchmarks.DEFAULT_API, Terminal.Cell("Ran", Terminal.Sign.PASSED)))
        Benchmarks.show(self.context.terminal, suite, results)
        if not started:
            raise BuildError(f'No device that the "{suite}" benchmark asked for starts on this machine.')
        return started

    @staticmethod
    def show(terminal: Terminal, suite: str, results: list[tuple[str | Terminal.Cell, ...]]) -> None:
        """Prints the results of a benchmark by graphics API."""
        terminal.group(f'Results of the "{suite}" benchmark', len(results))
        terminal.table(Benchmarks.RESULT_COLUMNS, results)
