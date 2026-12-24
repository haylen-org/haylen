from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_slice import SdkSlice


@dataclass(frozen=True)
class SdkJoinRequest:
    """What `haylen sdk join` asks an engine port to do: join the SDKs of the same port, engine sources and configuration that hold different slices, such as SDKs that several machines built side by side, into one SDK in a folder of its own."""

    manifests: tuple[SdkManifest, ...]
    folder: Path

    def slices(self, name: Callable[[SdkSlice], str]) -> dict[str, tuple[SdkManifest, SdkSlice]]:
        """Every slice to join by the name that the port gives it, with the manifest of its SDK. It fails when two SDKs hold the same slice or when the joined SDK would replace one of them."""
        if self.folder.resolve() in {manifest.folder for manifest in self.manifests}:
            raise InvalidOptionError(f"The joined SDK goes into `{Repository.shown(self.folder)}`, which holds one of the SDKs to join. Name another folder.")

        slices: dict[str, tuple[SdkManifest, SdkSlice]] = {}
        for manifest in self.manifests:
            for entry in manifest.slices:
                key = name(entry)
                if key in slices:
                    raise UnsupportedTargetError(f'More than one of the SDKs to join holds the slice "{key}". Join SDKs that hold different slices.')
                slices[key] = (manifest, entry)
        return slices
