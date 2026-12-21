from collections.abc import Mapping

from haylen.core.frozen import Frozen
from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_manifest import AppManifest
from haylen.model.resolved_value import ResolvedValue


class EngineSections:
    """The sections of `haylen.json` that the plugins of the engine read before any Lua runs and those that the tooling reads when it builds the app, which `project inspect` shows key by key with where each value comes from."""

    SECTIONS = ("graphics3d", "physics2d", "physics3d", "textures", "models", "xr", "modules")
    DEFAULT_ORIGIN = "the engine"
    DEFAULT_JUSTIFICATION = "The app leaves the key out, so the engine and the tooling take their default."

    @staticmethod
    def values(app: AppManifest) -> dict[str, ResolvedValue]:
        """Returns every key of the sections by its path, such as `physics3d.gravity`: the value that the app gives with the key of `haylen.json`, or none with the default as its origin. A section without keys, such as `modules`, is one key."""
        properties = SchemaValidator.read("haylen.schema.json")["properties"]
        values = {}
        for section in EngineSections.SECTIONS:
            keys = properties[section].get("properties")
            if keys is None:
                values[section] = EngineSections.value(app, section, app.document, section)
                continue
            given = app.section(section)
            for key in keys:
                values[f"{section}.{key}"] = EngineSections.value(app, f"{section}.{key}", given, key)
        return values

    @staticmethod
    def value(app: AppManifest, path: str, holder: Mapping[str, object], key: str) -> ResolvedValue:
        """Returns the value of a key that the app gives, null included, or none with the default as its origin."""
        if key not in holder:
            return ResolvedValue(None, EngineSections.DEFAULT_ORIGIN, EngineSections.DEFAULT_JUSTIFICATION)
        return ResolvedValue(Frozen.thaw(holder[key]), f'{app.origin} at "{path}"', "The app sets it.")

    @staticmethod
    def describe(app: AppManifest) -> dict[str, dict[str, object]]:
        return {key: value.describe() for key, value in EngineSections.values(app).items()}
