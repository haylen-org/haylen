from dataclasses import dataclass
from pathlib import Path

from haylen.model.configuration import Configuration


@dataclass(frozen=True)
class SdkRequest:
    """What `haylen sdk build` asks an engine port to build: the targets by name, the configuration, the architectures of each target, or the default ones when none are named, the revision of the engine sources, the folder to install the SDK into, whether the port builds its dynamic runtime instead of the slices that apps link, which only a port that declares the operation `dynamicRuntime` builds, and whether it builds the slices alone, without the parts that every slice shares, for an SDK that takes them from another one as they join, which only a port that declares the operation `slicesOnly` does."""

    targets: tuple[str, ...]
    configuration: Configuration
    architectures: tuple[str, ...] | None
    revision: str
    folder: Path
    dynamic_runtime: bool = False
    slices_only: bool = False
