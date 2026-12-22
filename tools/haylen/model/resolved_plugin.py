from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.core.frozen import Frozen
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_part import PluginPart
from haylen.model.plugin_reference import PluginReference


@dataclass(frozen=True)
class ResolvedPlugin:
    """A plugin of an app for one platform: its manifest, where it came from, the values of its parameters with the defaults applied and its native parts that apply to the platform and that the backend of the target reads, by name. A plugin without native parts there works with its Lua API alone. Its contributions for the platform are part of the merged contributions of the project."""

    manifest: PluginManifest
    reference: PluginReference
    parameters: Mapping[str, object]
    parts: Mapping[str, PluginPart]

    @property
    def id(self) -> str:
        return self.manifest.id

    @property
    def folder(self) -> Path:
        return self.manifest.folder

    @property
    def part_names(self) -> tuple[str, ...]:
        """The parts of the plugin on its platform: its Lua part, where it has one, and its native parts there."""
        lua = (PluginPart.LUA,) if PluginPart.LUA in self.manifest.parts else ()
        return (*lua, *sorted(self.parts))

    def part(self, name: str) -> PluginPart | None:
        return self.parts.get(name)

    def describe(self) -> dict[str, object]:
        return {
            "id": self.id,
            "origin": self.reference.origin,
            "version": self.manifest.version.text,
            "folder": str(self.folder),
            "parts": list(self.part_names),
            "parameters": Frozen.thaw(self.parameters),
            "permissions": list(self.manifest.permissions),
        }
