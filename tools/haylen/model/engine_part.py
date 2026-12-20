from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class EnginePart:
    """The engine part of a plugin that applies to a target: the id of the plugin, the folder of its CMake project, whose target `haylen-plugin-<id>` the backend builds, and the entry of the plugin contract that the generated list of the app hands the engine."""

    id: str
    cmake: Path
    entry: str

    @property
    def target(self) -> str:
        return f"haylen-plugin-{self.id}"
