from dataclasses import dataclass

from haylen.model.engine_target import EngineTarget
from haylen.model.operation import Operation


@dataclass(frozen=True, kw_only=True)
class PortDescription:
    """What an engine port declares before it builds anything: its name, the version of the engine port contract it implements, its own version, the targets it compiles the engine for, the host tools it needs, the host tools of the tooling that its SDK carries, such as the content tool that Release builds of apps run, and the optional operations it offers."""

    name: str
    contract: int
    version: str
    targets: tuple[EngineTarget, ...]
    tools: tuple[str, ...]
    host_tools: tuple[str, ...]
    operations: frozenset[Operation]

    def target(self, name: str) -> EngineTarget | None:
        return next((target for target in self.targets if target.name == name), None)
