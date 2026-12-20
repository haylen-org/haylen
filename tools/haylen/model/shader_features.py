from dataclasses import dataclass


@dataclass(frozen=True)
class ShaderFeatures:
    """What the features of 3D of `haylen.json` tell the compiler of the surface and raw shaders of an app, as the content tool reads them from the one table of the engine: whether the app draws in 3D at all, which an empty list turns off, and the features of the shaders of 3D whose variants the app leaves out, none for an app without the key."""

    draws3d: bool
    left_out: tuple[str, ...]
