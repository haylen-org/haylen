from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.engine.consumers import Consumers
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.product_request import ProductRequest
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.report_printer import ReportPrinter
from haylen.sdk.sdk_builder import SdkBuilder


class Deliverables:
    """Builds everything that ships or serves as an example and that the tests of the engine never compile: every target of the engine tree with the benchmarks and the starter C++ apps, the SDKs of this machine and of the web with their players, the consumer project, and every app of the samples that holds C++, the C++ apps on this machine and on the web and the Lua apps whose plugins have an engine part on the player. The tree is the one of `haylen engine test`, so it builds only what the tests left out, and everything else takes the SDK that the command just built. A part that fails leaves the parts that need nothing of it to build, so one run names every break."""

    @dataclass(frozen=True)
    class Part:
        """A piece of the build, by the name that the report shows, with the names of the parts that it needs."""

        name: str
        build: Callable[[], object]
        needs: tuple[str, ...] = ()

    @dataclass(frozen=True)
    class Outcome:
        """How a part ended, with the seconds that it took and the reason of a part that did not build."""

        name: str
        seconds: float
        problem: str | None = None

    WEB = "web"
    SAMPLES = Repository.ROOT / "samples"
    ENGINE = "Engine tree"
    CONSUMERS = "Consumer project"
    COLUMNS = (Terminal.Column("Part"), Terminal.Column("Result", shrink=1), Terminal.Column("Time"))

    def __init__(self, context: ToolingContext, registry: BackendRegistry, configuration: Configuration) -> None:
        self.context = context
        self.registry = registry
        self.configuration = configuration
        self.pipeline = AppPipeline(context, registry)

    def run(self) -> dict[str, object]:
        outcomes: list[Deliverables.Outcome] = []
        for part in self.parts():
            outcomes.append(self.build(part, outcomes))

        self.report(outcomes)
        failed = [outcome for outcome in outcomes if outcome.problem is not None]
        if failed:
            names = ", ".join(f'"{outcome.name}"' for outcome in failed)
            raise BuildError(f"{len(failed)} of the {len(outcomes)} parts did not build: {names}. The errors above name the files.")
        self.context.terminal.success("Everything that ships or serves as an example builds.")
        return {"parts": [{"name": outcome.name, "seconds": round(outcome.seconds, 1)} for outcome in outcomes]}

    def parts(self) -> list[Part]:
        """The parts in the order that they build, each after what it needs."""
        machine = self.registry.default_target(AppKind.CPP).name
        player = self.registry.default_target(AppKind.LUA).name
        parts = [Deliverables.Part(Deliverables.ENGINE, self.build_engine)]
        parts += [Deliverables.Part(Deliverables.sdk_name(target), lambda target=target: self.build_sdk(target)) for target in dict.fromkeys((machine, player, Deliverables.WEB))]
        parts.append(Deliverables.Part(Deliverables.CONSUMERS, self.build_consumers, (Deliverables.sdk_name(player),)))

        for folder in Deliverables.sample_folders():
            for target in Deliverables.targets(folder, machine, player):
                needs = tuple(Deliverables.sdk_name(needed) for needed in dict.fromkeys((target, player)))
                parts.append(Deliverables.Part(f"{Repository.shown(folder)} on {target}", lambda folder=folder, target=target: self.build_app(folder, target), needs))
        return parts

    @staticmethod
    def targets(folder: Path, machine: str, player: str) -> tuple[str, ...]:
        """The targets that compile the C++ of an app, none for an app that holds no C++."""
        if AppManifest.load(folder).kind is AppKind.CPP:
            return (machine, Deliverables.WEB)
        if any(folder.glob("plugins/*/engine")):
            return (player,)
        return ()

    @staticmethod
    def sample_folders() -> list[Path]:
        """The folder of every app of the samples, alone in its category or beside others."""
        return sorted(manifest.parent for pattern in ("*/haylen.json", "*/*/haylen.json") for manifest in Deliverables.SAMPLES.glob(pattern))

    @staticmethod
    def sdk_name(target: str) -> str:
        return f"SDK of {target}"

    def build(self, part: Part, before: list[Outcome]) -> Outcome:
        """Builds a part, shows the error of one that fails at once and leaves out one whose need did not build."""
        missing = next((outcome.name for outcome in before if outcome.name in part.needs and outcome.problem is not None), None)
        if missing is not None:
            return Deliverables.Outcome(part.name, 0.0, f'Left out, since "{missing}" did not build')

        start = self.context.clock.monotonic()
        problem = None
        try:
            part.build()
        except HaylenError as error:
            self.context.terminal.error(error.message, error.details)
            problem = "Failed"
        return Deliverables.Outcome(part.name, self.context.clock.monotonic() - start, problem)

    def build_engine(self) -> None:
        debug = Configuration.DEBUG.value
        tree = EngineTree(self.context, EngineTree.host_name(debug))
        tree.ensure(tree.command(debug, *EngineTree.host_options()))
        tree.build((), debug)

    def build_sdk(self, target: str) -> None:
        SdkBuilder(self.context, self.registry).build((target,), self.configuration, None, None)

    def build_consumers(self) -> None:
        Consumers(self.context, self.registry).run(["package"], self.configuration.value, None)

    def build_app(self, folder: Path, target: str) -> None:
        """Builds and verifies an app against the SDK of the configuration, which is installed by now, so the app never builds one of another configuration."""
        request = ProductRequest(folder, target, Configuration.DEBUG, self.configuration, None)
        product = self.pipeline.build(self.pipeline.prepare(self.pipeline.resolve(request, build_sdk=False)))
        ReportPrinter.verification(self.pipeline.verify(product), self.context.terminal, f"`{Repository.shown(product.path)}`")

    def report(self, outcomes: list[Outcome]) -> None:
        self.context.terminal.group("Parts", len(outcomes))
        rows = []
        for outcome in outcomes:
            sign = Terminal.Sign.PASSED if outcome.problem is None else Terminal.Sign.FAILED
            rows.append((outcome.name, Terminal.Cell(outcome.problem or "Built", sign), f"{outcome.seconds / 60:.1f} min"))
        self.context.terminal.table(Deliverables.COLUMNS, rows)
