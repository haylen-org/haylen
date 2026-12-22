from dataclasses import dataclass
from pathlib import Path

from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target


@dataclass(frozen=True, kw_only=True)
class PrebuildRequest:
    """What `haylen plugin package` asks a backend to build: the engine part of a plugin, by its id, the entries that it exports, the one of the engine scope first, the folder of the plugin and the folder of its CMake project, for one target of the backend, with the target of each architecture, its oldest system version settled, and the SDK slice that serves it, a folder for the build trees and the folder where the binaries go."""

    id: str
    entries: tuple[str, ...]
    plugin: Path
    source: Path
    target: str
    architectures: tuple[tuple[Target, SelectedSdk], ...]
    folder: Path
    output: Path

    @property
    def title(self) -> str:
        return f'the engine part of the plugin "{self.id}"'
