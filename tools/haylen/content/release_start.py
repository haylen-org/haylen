from collections.abc import Mapping
from dataclasses import dataclass


@dataclass(frozen=True)
class ReleaseStart:
    """What a device that holds nothing of a release needs before the app starts: the files that every device downloads whole, which are the manifests and the shards of the code of the app, the bytes of the content that every device brings after them, and the bytes that only the devices of one shader language bring, by the name that the shader compiler gives the language."""

    files: tuple[str, ...]
    content_bytes: int
    language_bytes: Mapping[str, int]
