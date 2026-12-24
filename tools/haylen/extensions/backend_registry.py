import operator
from collections import Counter
from collections.abc import Callable, Collection, Iterable, Mapping
from dataclasses import dataclass
from importlib import metadata
from typing import ClassVar

from haylen.core.errors.incompatible_extension_error import IncompatibleExtensionError
from haylen.core.errors.missing_operation_error import MissingOperationError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.contract import Contract
from haylen.extensions.engine_port import EnginePort
from haylen.extensions.platform_backend import PlatformBackend
from haylen.model.app_kind import AppKind
from haylen.model.app_target import AppTarget
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.engine_target import EngineTarget
from haylen.model.operation import Operation
from haylen.model.override_section import OverrideSection
from haylen.model.platform_description import PlatformDescription
from haylen.model.port_description import PortDescription


class BackendRegistry:
    """The backends and engine ports installed with the tooling, which it finds through their entry points, the internal ones like the external ones. It gives the core their descriptions without importing any of them by name, refuses an extension of another contract version and matches a backend target with the engine port that builds the engine for it by their contract and capabilities."""

    WORK: ClassVar[Mapping[Operation, str]] = {
        Operation.RUN: "run apps",
        Operation.PACKAGE: "package apps",
        Operation.SIGN: "create signing keys",
        Operation.TEST: "run UI tests",
        Operation.CHECK: "check how apps start",
        Operation.PREBUILD: "build prebuilt engine parts",
    }

    @dataclass(frozen=True)
    class Entry:
        """A backend with the name of its entry point and the description it declared."""

        name: str
        backend: PlatformBackend
        description: PlatformDescription

    @dataclass(frozen=True)
    class Port:
        """An engine port with the name of its entry point and the description it declared."""

        name: str
        port: EnginePort
        description: PortDescription

    def __init__(self, context: ToolingContext, backends: Iterable[tuple[str, Callable[[], type]]], ports: Iterable[tuple[str, Callable[[], type]]]) -> None:
        self.context = context
        self.problems: list[str] = []
        self.entries = [entry for entry in (self.load_backend(name, loader) for name, loader in backends) if entry is not None]
        self.ports = [port for port in (self.load_port(name, loader) for name, loader in ports) if port is not None]
        self.check_names()

    @staticmethod
    def discover(context: ToolingContext) -> BackendRegistry:
        """Finds every backend and engine port that the Python environment of the tooling has installed."""
        backends = [(point.name, point.load) for point in metadata.entry_points(group=Contract.BACKEND_GROUP)]
        ports = [(point.name, point.load) for point in metadata.entry_points(group=Contract.ENGINE_PORT_GROUP)]
        return BackendRegistry(context, sorted(backends, key=operator.itemgetter(0)), sorted(ports, key=operator.itemgetter(0)))

    def load_backend(self, name: str, loader: Callable[[], type]) -> BackendRegistry.Entry | None:
        try:
            backend = loader()(self.context)
            description = backend.describe() if isinstance(backend, PlatformBackend) else None
        except Exception as error:
            self.problems.append(f'The backend "{name}" does not load, since it fails with "{BackendRegistry.reason(error)}". Install a version of it that works with this tooling, or uninstall it.')
            return None
        if description is None:
            self.problems.append(f'The backend "{name}" does not load, since it is not a backend of Haylen. Install a version of it that works with this tooling, or uninstall it.')
            return None
        if description.contract != Contract.BACKEND:
            self.problems.append(
                f'The backend "{name}" implements the backend contract {description.contract}, and this tooling implements {Contract.BACKEND}. Install the version of the backend for contract {Contract.BACKEND}.'
            )
            return None
        return BackendRegistry.Entry(name, backend, description)

    def load_port(self, name: str, loader: Callable[[], type]) -> BackendRegistry.Port | None:
        try:
            port = loader()(self.context)
            description = port.describe() if isinstance(port, EnginePort) else None
        except Exception as error:
            self.problems.append(
                f'The engine port "{name}" does not load, since it fails with "{BackendRegistry.reason(error)}". Install a version of it that works with this tooling, or uninstall it.'
            )
            return None
        if description is None:
            self.problems.append(f'The engine port "{name}" does not load, since it is not an engine port of Haylen. Install a version of it that works with this tooling, or uninstall it.')
            return None
        if description.contract != Contract.ENGINE_PORT:
            self.problems.append(
                f'The engine port "{name}" implements the engine port contract {description.contract}, and this tooling implements {Contract.ENGINE_PORT}. Install the version of the port for contract {Contract.ENGINE_PORT}.'
            )
            return None
        return BackendRegistry.Port(name, port, description)

    @staticmethod
    def reason(error: Exception) -> str:
        """What an extension that does not load failed with, which tells its author what to change, such as the field that its description lacks."""
        text = str(error).strip()
        return f"{type(error).__name__}: {text}" if text else type(error).__name__

    @staticmethod
    def type_prefix(backend: str) -> str:
        """The name of a backend in camelCase, which the contribution types of the backend take in front, such as `testPort` for `test-port`."""
        first, *others = backend.split("-")
        return first + "".join(word.capitalize() for word in others)

    def check_names(self) -> None:
        """Refuses a contribution type that is neither a type of the core nor named after its backend, two extensions that declare one target or one section of `haylen.json`, since nothing could tell which one serves it, and two backends that read one type of the core on one platform with other fields or another merge, since the contributions of a platform are checked once for all of its backends."""
        for kind, installed in (("backend", self.entries), ("engine port", self.ports)):
            for name, count in Counter(extension.name for extension in installed).items():
                if count > 1:
                    self.problems.append(f'{count} installed packages bring the {kind} "{name}", so nothing tells which one serves its targets. Keep one of them.')
        seen: dict[str, str] = {}
        for entry in self.entries:
            prefix = BackendRegistry.type_prefix(entry.description.name)
            for kind in entry.description.contribution_types.values():
                if kind.name not in CoreContributions.NAMES and not kind.name.startswith(f"{prefix}."):
                    self.problems.append(
                        f'The backend "{entry.name}" declares the contribution type "{kind.name}". Its types are types of the core or start with "{prefix}.", such as "{prefix}.{kind.name.rpartition(".")[2]}".'
                    )
            names = [f'the target "{target.name}"' for target in entry.description.targets]
            names += [f'the section "platforms.{section}"' for section in entry.description.override_sections]
            for name in names:
                if name in seen and seen[name] != entry.name:
                    self.problems.append(f'The backends "{seen[name]}" and "{entry.name}" both declare {name}. Uninstall one of them.')
                seen.setdefault(name, entry.name)
        self.check_shared_types()

        port_targets: dict[str, str] = {}
        for port in self.ports:
            for target in port.description.targets:
                if target.name in port_targets:
                    self.problems.append(f'The engine ports "{port_targets[target.name]}" and "{port.name}" both build the engine for "{target.name}". Uninstall one of them.')
                port_targets.setdefault(target.name, port.name)

    def check_shared_types(self) -> None:
        shared: dict[tuple[str, str], tuple[str, ContributionType]] = {}
        for entry in self.entries:
            for kind in entry.description.contribution_types.values():
                for platform in sorted(kind.platforms):
                    owner, known = shared.setdefault((kind.name, platform), (entry.name, kind))
                    if (known.schema, known.identity, known.merge, known.joined) != (kind.schema, kind.identity, kind.merge, kind.joined):
                        self.problems.append(f'The backends "{owner}" and "{entry.name}" read the contribution type "{kind.name}" on "{platform}" in two ways. Uninstall one of them.')

    def require_healthy(self) -> None:
        if self.problems:
            raise IncompatibleExtensionError("The installed backends and engine ports have these problems:\n" + "\n".join(f"  {problem}" for problem in self.problems))

    def targets(self) -> list[AppTarget]:
        return [target for entry in self.entries for target in entry.description.targets]

    def targets_named_by(self, slices: Collection[tuple[str, str]]) -> list[str]:
        """The names of the targets whose system and environment a list of slices names, such as the targets that an SDK was built for."""
        return [target.name for target in self.targets() if (target.target.system, target.target.environment.value) in slices]

    def target(self, name: str) -> AppTarget:
        return self.entry(name).description.target(name)

    def entry(self, target: str) -> BackendRegistry.Entry:
        """The backend that declares a target, with its description."""
        self.require_healthy()
        for entry in self.entries:
            if entry.description.target(target) is not None:
                return entry
        known = ", ".join(f'"{known.name}"' for known in self.targets())
        raise UnsupportedTargetError(f'No installed backend builds the target "{target}". The targets are {known}, and "haylen doctor" shows what each one needs.')

    def entry_for(self, target: str, operation: Operation) -> BackendRegistry.Entry:
        """The backend that declares a target, or a failure that names the targets which offer the operation when this one does not."""
        entry = self.entry(target)
        if operation in entry.description.operations:
            return entry
        able = ", ".join(f'"{known.name}"' for other in self.entries if operation in other.description.operations for known in other.description.targets)
        others = f"The targets that do are {able}." if able else "No installed target does."
        raise MissingOperationError(f'The target "{target}" does not {BackendRegistry.WORK.get(operation, f"{operation.value} apps")}. {others}')

    def default_target(self, kind: AppKind) -> AppTarget:
        """Returns the target that `app run` takes on this machine when the command names none, which a backend marks as the default of its host for the kind of the app."""
        self.require_healthy()
        host = Host.system()
        defaults = [target for target in self.targets() if kind in target.host_default and host in target.hosts]
        if len(defaults) != 1:
            raise UnsupportedTargetError(f'No single target is the default of "{kind.value}" apps on "{host}", so name one with "--target". The command "haylen doctor" lists the targets.')
        return defaults[0]

    def port_for(self, target: AppTarget) -> tuple[BackendRegistry.Port, EngineTarget]:
        """Returns the engine port that builds the engine for a backend target, which it finds by the system, environment, toolchain, binary interfaces and capabilities of its targets, never by their names."""
        self.require_healthy()
        system = target.target
        reasons = []
        for port in self.ports:
            for candidate in port.description.targets:
                reason = candidate.mismatch(target)
                if reason is None:
                    return port, candidate
                if (candidate.target.system, candidate.target.environment) == (system.system, system.environment):
                    reasons.append(f'The installed engine port "{port.name}" builds for that system, but does not match. {reason}')
        raise UnsupportedTargetError(
            f'No installed engine port builds the engine for "{target.name}", which runs on "{system.system}" on "{system.environment.value}" with "{system.toolchain}". {" ".join(reasons) or "Install the port of that target into the environment of the tooling."}'
        )

    def override_sections(self) -> Mapping[str, OverrideSection]:
        return {name: section for entry in self.entries for name, section in entry.description.override_sections.items()}

    def contribution_types(self, platform: str) -> Mapping[str, ContributionType]:
        return {kind.name: kind for entry in self.entries for kind in entry.description.contribution_types.values() if platform in kind.platforms}

    def development_environment(self) -> frozenset[str]:
        """The platforms where an installed backend starts the Debug runs of apps with the variables of the `developmentEnvironment` contributions of plugins."""
        return frozenset(platform for entry in self.entries for platform in entry.description.development_environment)

    def plugin_parts(self) -> Mapping[str, frozenset[str]]:
        """The platforms where an installed backend reads each part of plugins."""
        parts: dict[str, set[str]] = {}
        for entry in self.entries:
            for name, platforms in entry.description.plugin_parts.items():
                parts.setdefault(name, set()).update(platforms)
        return {name: frozenset(platforms) for name, platforms in parts.items()}
