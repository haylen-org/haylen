from dataclasses import dataclass

from haylen.model.app_kind import AppKind
from haylen.model.capability import Capability
from haylen.model.target import Target


@dataclass(frozen=True, kw_only=True)
class AppTarget:
    """A target that a backend builds apps for: the target itself, the platform name that plugins and native libraries use for it, the architectures that a request without `--architecture` builds, the kinds of apps it builds, the systems of the machines that build it, the kinds of apps whose `app run` takes it by default on those machines, the capabilities of the system that it needs of the engine port, such as `dynamicLibraries`, the content profile that its protected releases are built for, which the targets of one store share, and the sentence that describes it."""

    target: Target
    platform: str
    default_architectures: tuple[str, ...]
    kinds: frozenset[AppKind]
    hosts: frozenset[str]
    host_default: frozenset[AppKind]
    requires: frozenset[Capability]
    release_profile: str
    description: str
    # The kind of device whose Metal libraries the shaders of an app carry, as the shader compiler takes it, or none for a target that draws without Metal.
    metal_library: str | None = None

    @property
    def name(self) -> str:
        return self.target.name

    def describe(self) -> dict[str, object]:
        return {
            **self.target.describe(),
            "platform": self.platform,
            "defaultArchitectures": list(self.default_architectures),
            "kinds": sorted(kind.value for kind in self.kinds),
            "hosts": sorted(self.hosts),
            "requires": sorted(capability.value for capability in self.requires),
            "releaseProfile": self.release_profile,
            "description": self.description,
        }
