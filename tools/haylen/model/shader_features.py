from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field


@dataclass(frozen=True)
class ShaderFeatures:
    """What the features of 3D of `haylen.json` tell the compiler of the surface and raw shaders of an app, as the content tool reads them from the one table of the engine: whether the app draws in 3D at all, which an empty list turns off, the features of the shaders of 3D whose variants the app leaves out, none for an app without the key, every feature of 3D that a list may name, the ones that the app keeps, and the features of 3D that keep each feature of the shaders."""

    draws3d: bool
    left_out: tuple[str, ...]
    names: tuple[str, ...] = ()
    kept: tuple[str, ...] = ()
    kept_by: Mapping[str, tuple[str, ...]] = field(default_factory=dict)

    def left_out_by(self, features: Sequence[str]) -> tuple[str, ...]:
        """The features of the shaders whose variants a material graph leaves out that names these features of the app, those that none of them keeps."""
        return tuple(name for name, owners in self.kept_by.items() if not set(owners) & set(features))
