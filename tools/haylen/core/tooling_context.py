from collections.abc import Mapping
from dataclasses import dataclass

from haylen.core.clock import Clock
from haylen.core.engine_revision import EngineRevision
from haylen.core.process import Process
from haylen.core.terminal import Terminal


@dataclass(frozen=True)
class ToolingContext:
    """What every command, backend and engine port of the tooling shares: the terminal that reports the steps, the runner of native tools, the clock that bounds every wait, which tests move themselves, the jobs that a build may run at once, the environment of the command, whether a build goes on after a step that failed, which `--keep-going` asks for, and the revision of the engine sources, which a context made from another one shares with it."""

    terminal: Terminal
    process: Process
    clock: Clock
    jobs: int
    environment: Mapping[str, str]
    keep_going: bool = False
    engine_revision: EngineRevision | None = None

    def __post_init__(self) -> None:
        if self.engine_revision is None:
            object.__setattr__(self, "engine_revision", EngineRevision(self.terminal, self.clock))
