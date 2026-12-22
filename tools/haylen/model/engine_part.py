from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart


@dataclass(frozen=True)
class EnginePart:
    """The engine part of a plugin that applies to one target: the id of the plugin, the entry of the plugin contract that the generated list of the app hands the engine, either the folder of its CMake project, whose target `haylen-plugin-<id>` the backend builds, or the prebuilt slices of the target, by kind, whose files the resolution already checked, its scope, `engine` or `process`, and the services that the `choose` of the `engine` section of `haylen.json` gives a part of the process, which joins the plugins of the process before any package opens."""

    id: str
    entry: str
    cmake: Path | None
    prebuilt: PrebuiltEnginePart | None
    slices: tuple[PrebuiltEnginePart.Slice, ...]
    scope: str = "engine"
    chooses: tuple[str, ...] = ()

    @property
    def target(self) -> str:
        return f"haylen-plugin-{self.id}"

    def library(self, kind: PrebuiltEnginePart.Kind) -> PrebuiltEnginePart.Slice:
        """The prebuilt slice of a kind that a backend links or loads, failing with what to package when the plugin ships none."""
        for candidate in self.slices:
            if candidate.kind is kind:
                return candidate
        held = ", ".join(candidate.text for candidate in self.slices)
        raise UnsupportedTargetError(
            f'The prebuilt engine part of the plugin "{self.id}" holds {held} for this target, and the build needs its {kind.value} library. Package it for the target of the build with "haylen plugin package".'
        )

    def path(self, name: str) -> Path:
        """The path of a file of a prebuilt slice."""
        assert self.prebuilt is not None
        return self.prebuilt.path(name)
