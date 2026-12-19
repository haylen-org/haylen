from collections.abc import Mapping
from dataclasses import dataclass


@dataclass(frozen=True)
class PluginPart:
    """One part of a plugin in its `plugin.json`: its name, the platforms that it names itself, or none where it applies to every platform of the plugin whose backend reads it, and its other fields. The Lua part holds the Lua API of the plugin, and every other part is a native part, which runs the plugin natively where it applies."""

    LUA = "lua"
    ENGINE = "engine"
    APPLE = "apple"
    ANDROID = "android"
    WEB = "web"

    name: str
    platforms: tuple[str, ...] | None
    fields: Mapping[str, object]

    @property
    def native(self) -> bool:
        return self.name != PluginPart.LUA

    def names(self, platform: str) -> bool:
        """Whether the part applies to a platform where a backend reads it: every platform of the plugin, or the ones that the part names."""
        return self.platforms is None or platform in self.platforms

    def field(self, name: str) -> str | None:
        value = self.fields.get(name)
        return None if value is None else str(value)
