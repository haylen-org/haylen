from collections.abc import Mapping
from dataclasses import dataclass

from haylen.core.clock import Clock
from haylen.core.process import Process
from haylen.core.terminal import Terminal


@dataclass(frozen=True)
class ToolingContext:
    """What every command, backend and engine port of the tooling shares: the terminal that reports the steps, the runner of native tools, the clock that bounds every wait, which tests move themselves, the jobs that a build may run at once, the environment of the command and whether a build goes on after a step that failed, which "--keep-going" asks for."""

    terminal: Terminal
    process: Process
    clock: Clock
    jobs: int
    environment: Mapping[str, str]
    keep_going: bool = False
