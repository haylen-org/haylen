from dataclasses import dataclass

from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_target import AppTarget
from haylen.model.capability import Capability
from haylen.model.target import Target


@dataclass(frozen=True, kw_only=True)
class EngineTarget:
    """A target that an engine port compiles the engine for: the target itself, the C++ runtime it links, its graphics APIs, the shader languages of their devices, its XR runtimes and the capabilities of the system that the engine uses there."""

    target: Target
    runtime: str
    graphics_apis: tuple[str, ...]
    shader_languages: tuple[str, ...]
    xr_runtimes: tuple[str, ...]
    capabilities: frozenset[Capability]

    @property
    def name(self) -> str:
        return self.target.name

    def mismatch(self, needed: AppTarget) -> str | None:
        """Returns why the engine of this target does not serve a target of a backend, or nothing when it does."""
        reason = needed.target.mismatch(self.target)
        if reason is not None:
            return reason
        missing = sorted(capability.value for capability in needed.requires - self.capabilities)
        if missing:
            return f"It lacks the capabilities {SchemaValidator.choices(missing, 'and')} that the backend needs."
        return None
