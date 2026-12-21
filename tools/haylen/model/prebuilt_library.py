from dataclasses import dataclass
from pathlib import Path

from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.target import Target


@dataclass(frozen=True)
class PrebuiltLibrary:
    """A binary of the engine part of a plugin that a backend built for `haylen plugin package` into the folder of the binaries: its kind, the target of the architectures it holds with the oldest system version it runs on, its file and the import library of a DLL."""

    kind: PrebuiltEnginePart.Kind
    target: Target
    file: Path
    import_library: Path | None = None
