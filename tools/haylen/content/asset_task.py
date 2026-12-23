from collections.abc import Callable, Mapping
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class AssetTask:
    """One file of a package that the model tool prepares: its package path and where it lies, the package path of what the preparation writes, the options that decide the result besides the file and the tool, and the work, which writes the result at the path it receives."""

    path: str
    source: Path
    output: str
    options: Mapping[str, object]
    work: Callable[[Path], None]
