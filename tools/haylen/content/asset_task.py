from collections.abc import Callable, Mapping
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class AssetTask:
    """One file of a package that the model tool prepares: its package path and where it lies, the package path of what the preparation writes, the options that decide the result besides the files and the tool, and the work, which writes the result at the path it receives, or nothing for a file that the package takes as it is. A file made of several, such as a `.gltf` file with its buffers, also names the other files that decide the result, the files that the work may write beside the result and the files that the package then leaves out."""

    path: str
    source: Path
    output: str
    options: Mapping[str, object]
    work: Callable[[Path], None]
    parts: tuple[Path, ...] = ()
    companions: tuple[str, ...] = ()
    replaces: tuple[str, ...] = ()

    @property
    def outputs(self) -> tuple[str, ...]:
        """The package path of every file that the preparation may write."""
        return (self.output, *self.companions)
