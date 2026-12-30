import argparse
import re
from collections.abc import Mapping
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.app_target import AppTarget
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.tool_status import ToolStatus
from haylen.sdk.sdk_catalog import SdkCatalog
from haylen.toolchains.blender import Blender


class DoctorCommand(Command):
    PATH = ("doctor",)
    HELP = 'Show what this machine has and lacks for every target, or for the one that "--target" names: its backend, its engine port, its SDKs, the tools it needs with their versions and the operations of its backend, and the optional tools, such as Blender, which imports models of other formats. It downloads nothing and accepts no license.'

    @dataclass(frozen=True)
    class Examination:
        """What the doctor found for one target of a backend: the engine port that builds the engine for it, or why none does, the installed SDKs of the current engine sources and of other sources, the installed SDKs of it that this tooling cannot use with the sentence of each, the tools it needs and its problems."""

        backend: BackendRegistry.Entry
        target: AppTarget
        port: str
        port_version: str
        port_target: str
        port_problem: str
        current: tuple[SdkManifest, ...]
        outdated: bool
        unusable: tuple[SdkCatalog.Unusable, ...]
        unusable_sentences: tuple[str, ...]
        builds_here: bool
        tools: tuple[dict[str, object], ...]
        problems: tuple[str, ...]

        @property
        def ready(self) -> bool:
            return not self.problems and bool(self.current) and all(not tool["problem"] for tool in self.tools)

    TARGET_COLUMNS = (
        Terminal.Column("Target", style=Terminal.EXPRESSION),
        Terminal.Column("Backend"),
        Terminal.Column("Engine port", shrink=1),
        Terminal.Column("SDK", shrink=2),
        Terminal.Column("State"),
    )
    OPTIONAL_COLUMNS = (
        Terminal.Column("Tool"),
        Terminal.Column("Version", shrink=2),
        Terminal.Column("Used for", shrink=1),
        Terminal.Column("Path", shrink=3, cut=True, stacks=True),
    )
    # What each optional tool does, which the doctor shows beside it.
    BLENDER_USE = "Imports and exports models of other formats than glTF"
    TOOL_COLUMNS = (
        Terminal.Column("Tool"),
        Terminal.Column("Version", shrink=3),
        Terminal.Column("Targets", shrink=1),
        Terminal.Column("Path", shrink=2, cut=True, stacks=True),
    )
    # The targets that the doctor examines at the same time.
    CHECKS_AT_ONCE = 4
    # The most targets that the row of a tool names one by one, past which it counts them.
    NAMED_TARGETS = 3
    # The version number in the first line that a tool prints of itself, such as "4.4.3" in "cmake version 4.4.3".
    VERSION = re.compile(r"\d+(?:\.\d+)+")

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument("--target", help="The target to check, every target by default.")

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        registry = session.registry
        targets = [registry.target(arguments.target)] if arguments.target else registry.targets()
        survey = session.sdks.survey()
        revision = session.context.engine_revision.read()
        # Each check waits for the tools of the system, such as Xcode, to answer, so several targets wait at once.
        with ThreadPoolExecutor(DoctorCommand.CHECKS_AT_ONCE) as checks:
            examinations = list(checks.map(lambda target: DoctorCommand.examine(registry.entry(target.name), target, registry, survey, revision), targets))
        blender = Blender.status(session.context.process, session.context.environment)
        if not session.structured:
            problems = [*registry.problems, *(unusable.sentence(registry.targets_named_by(unusable.slices)) for unusable in survey.unusable)]
            DoctorCommand.show(session.terminal, examinations, problems, bool(arguments.target))
            DoctorCommand.show_optional(session.terminal, blender)
        targets_described = [DoctorCommand.describe(examination) for examination in examinations]
        optional = [{**blender.describe(), "use": DoctorCommand.BLENDER_USE}]
        return {"host": {"system": Host.system(), "architecture": Host.architecture()}, "problems": list(registry.problems), "targets": targets_described, "optionalTools": optional}

    @staticmethod
    def show_optional(terminal: Terminal, blender: ToolStatus) -> None:
        """Prints the optional tools, which no target needs, with what each one is for, and how to install the ones that this machine lacks, which is no problem of the machine."""
        sign = Terminal.Sign.READY if blender.ready else Terminal.Sign.IDLE
        version = blender.version or ""
        terminal.group("Optional tools", 1)
        terminal.table(DoctorCommand.OPTIONAL_COLUMNS, [(Terminal.Cell(blender.name, sign), version, DoctorCommand.BLENDER_USE, str(blender.path or ""))])
        if blender.problem:
            terminal.item(Terminal.Sign.IDLE, blender.problem)

    @staticmethod
    def show(terminal: Terminal, examinations: list[DoctorCommand.Examination], machine_problems: list[str], single: bool) -> None:
        """Prints the host, a table of the targets with their state, a table of the tools they need, each once with the targets that need it, and every problem once: those of the backends, the engine ports and the SDKs of this machine that this tooling cannot use, then those of the targets."""
        terminal.group(f"Haylen {Repository.engine_version()} on {Host.system()} {Host.architecture()}")
        terminal.group("Targets", len(examinations))
        terminal.table(DoctorCommand.TARGET_COLUMNS, [DoctorCommand.target_row(examination) for examination in examinations])
        if single:
            examination = examinations[0]
            operations = ", ".join(sorted(operation.value for operation in examination.backend.description.operations))
            terminal.rows([("Description", examination.target.description), ("Operations", operations)])

        tools = DoctorCommand.tool_rows(examinations)
        if tools:
            # The tools of one target need no column that names their targets.
            columns = [column for column in DoctorCommand.TOOL_COLUMNS if not single or column.title != "Targets"]
            rows = [(tool, version, path) for tool, version, _, path in tools] if single else tools
            terminal.group("Tools", len(tools))
            terminal.table(columns, rows)

        problems = list(dict.fromkeys([*machine_problems, *(problem for examination in examinations for problem in DoctorCommand.problems_of(examination))]))
        if problems:
            terminal.group("Problems", len(problems))
            for problem in problems:
                terminal.item(Terminal.Sign.FAILED, problem)

    @staticmethod
    def target_row(examination: DoctorCommand.Examination) -> tuple[str | Terminal.Cell, ...]:
        target = examination.target
        port = examination.port
        if port and examination.port_target != target.name:
            port = f"{port} as {examination.port_target}"
        sdk = ", ".join(manifest.configuration.value for manifest in examination.current)
        if not sdk and examination.outdated:
            sdk = "Outdated"
        return (target.name, examination.backend.description.name, port, sdk, DoctorCommand.state(examination))

    @staticmethod
    def state(examination: DoctorCommand.Examination) -> Terminal.Cell:
        """The state of a target: whether this machine builds it, what keeps it from building and whether its SDK still has to be built, which the first app build does."""
        if not examination.builds_here:
            return Terminal.Cell("Other host", Terminal.Sign.UNREACHABLE)
        if examination.unusable:
            return Terminal.Cell(examination.unusable[0].state, Terminal.Sign.UNREACHABLE)
        if examination.port_problem or examination.problems or any(tool["problem"] for tool in examination.tools):
            return Terminal.Cell("Problems", Terminal.Sign.FAILED)
        if not examination.current:
            return Terminal.Cell("No SDK yet", Terminal.Sign.IDLE)
        return Terminal.Cell("Ready", Terminal.Sign.READY)

    @staticmethod
    def tool_rows(examinations: list[DoctorCommand.Examination]) -> list[tuple[str | Terminal.Cell, ...]]:
        """A row for every tool, once for every version and path that the targets found it at, with the targets that need it."""
        found: dict[tuple, list[str]] = {}
        tools: dict[tuple, dict[str, object]] = {}
        for examination in examinations:
            for tool in examination.tools:
                key = (tool["name"], tool["version"], tool["path"], tool["problem"])
                tools[key] = tool
                found.setdefault(key, []).append(examination.target.name)
        rows = []
        for key, tool in tools.items():
            names = found[key]
            targets = ", ".join(names) if len(names) <= DoctorCommand.NAMED_TARGETS else f"{len(names)} targets"
            rows.append((DoctorCommand.tool_cell(tool), DoctorCommand.version(tool), targets, DoctorCommand.tool_path(tool)))
        return rows

    @staticmethod
    def tool_cell(tool: Mapping[str, object]) -> Terminal.Cell:
        if tool["problem"]:
            return Terminal.Cell(str(tool["name"]), Terminal.Sign.FAILED)
        if tool["path"] is None:
            return Terminal.Cell(str(tool["name"]), Terminal.Sign.IDLE)
        return Terminal.Cell(str(tool["name"]), Terminal.Sign.READY)

    @staticmethod
    def version(tool: Mapping[str, object]) -> str:
        """The version number that a tool reports, or nothing when it reports none."""
        if not tool["version"]:
            return ""
        match = DoctorCommand.VERSION.search(str(tool["version"]))
        return match[0] if match else str(tool["version"])

    @staticmethod
    def tool_path(tool: Mapping[str, object]) -> str:
        """Where a tool is, or, for a pinned tool that is not in `.tools` yet, that the first build that needs it downloads it."""
        if tool["path"] is None and not tool["problem"]:
            return "Downloads with the first build"
        return str(tool["path"] or "")

    @staticmethod
    def problems_of(examination: DoctorCommand.Examination) -> list[str]:
        tools = [str(tool["problem"]) for tool in examination.tools if tool["problem"]]
        return [*([examination.port_problem] if examination.port_problem else []), *examination.problems, *tools]

    @staticmethod
    def examine(backend: BackendRegistry.Entry, target: AppTarget, registry: BackendRegistry, survey: SdkCatalog.Survey, revision: str) -> DoctorCommand.Examination:
        system = target.target
        found: BackendRegistry.Port | None = None
        port = port_version = port_target = port_problem = ""
        try:
            found, matched = registry.port_for(target)
            port = found.description.name
            port_version = found.description.version
            port_target = matched.name
        except HaylenError as error:
            port_problem = error.message

        slices = [manifest for manifest in survey.manifests for entry in manifest.slices if entry.system == system.system and entry.environment is system.environment]
        current = tuple(manifest for manifest in slices if manifest.revision == revision)
        named = (system.system, system.environment.value)
        unusable = tuple(sdk for sdk in survey.unusable if named in sdk.slices)
        sentences = tuple(sdk.sentence(registry.targets_named_by(sdk.slices)) for sdk in unusable)
        builds_here = Host.system() in target.hosts
        problems = list(sentences)
        tools: tuple[dict[str, object], ...] = ()
        if not builds_here:
            problems.append(f'The target "{target.name}" builds only on {", ".join(sorted(target.hosts))}, and this machine runs "{Host.system()}".')
        else:
            reports = [backend.backend.check_environment(system.of_architecture(target.default_architectures[0]))]
            # The first app build compiles the engine too, so what its engine port needs belongs to the target.
            if found is not None:
                reports.append(found.port.check_environment(port_target))
            needed = {tool.name: tool for report in reports for tool in report.tools}
            tools = tuple(tool.describe() for tool in needed.values())
            problems = list(dict.fromkeys([*problems, *(problem for report in reports for problem in report.problems)]))
        return DoctorCommand.Examination(
            backend, target, port, port_version, port_target, port_problem, current, bool(slices) and not current, unusable, sentences, builds_here, tools, tuple(problems)
        )

    @staticmethod
    def describe(examination: DoctorCommand.Examination) -> dict[str, object]:
        """The result of one target in structured output."""
        target = examination.target
        port = examination.port_problem or f'"{examination.port}" {examination.port_version} builds the engine for it as "{examination.port_target}".'
        if examination.unusable and not examination.current:
            sdk = examination.unusable_sentences[0]
        elif examination.current:
            sdk = ", ".join(f"`{Repository.shown(manifest.folder)}` ({manifest.configuration.value})" for manifest in examination.current)
        elif examination.outdated:
            sdk = f'The installed SDKs were built from other engine sources. Build them again with "haylen sdk build --target {target.name}".'
        else:
            sdk = f'No SDK is installed. Build it with "haylen sdk build --target {target.name}".'
        return {
            "target": target.describe(),
            "backend": examination.backend.description.name,
            "operations": sorted(operation.value for operation in examination.backend.description.operations),
            "port": port,
            "sdk": sdk,
            "tools": list(examination.tools),
            "problems": list(examination.problems),
            "ready": examination.ready,
        }
