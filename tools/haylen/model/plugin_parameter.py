from collections.abc import Callable, Mapping
from dataclasses import dataclass
from typing import ClassVar

from haylen.core.errors.invalid_manifest_error import InvalidManifestError


@dataclass(frozen=True)
class PluginParameter:
    """A value that an app gives a plugin in `haylen.json`, with its type, the platforms it applies to and its default. A `file` is a path relative to the app folder. A secret parameter takes its value from the environment variable that `environment` names alone and reaches the tool extensions of the plugin, and its engine part, compiled into the program of the app and never into its package, when `engine` is true."""

    CHECKS: ClassVar[dict[str, Callable[[object], bool]]] = {
        "string": lambda value: isinstance(value, str),
        "file": lambda value: isinstance(value, str),
        "number": lambda value: isinstance(value, int | float) and not isinstance(value, bool),
        "integer": lambda value: isinstance(value, int) and not isinstance(value, bool),
        "boolean": lambda value: isinstance(value, bool),
        "array": lambda value: isinstance(value, tuple | list),
        "object": lambda value: isinstance(value, Mapping),
    }
    TYPE_WORDS: ClassVar[dict[str, str]] = {
        "string": "a text",
        "file": "the path of a file",
        "number": "a number",
        "integer": "a whole number",
        "boolean": "true or false",
        "array": "a list",
        "object": "an object",
    }

    name: str
    type: str
    description: str
    platforms: tuple[str, ...] | None
    required: bool
    has_default: bool
    default: object
    environment: str | None = None
    engine: bool = False

    @staticmethod
    def parse(name: str, entry: Mapping[str, object]) -> PluginParameter:
        platforms = entry.get("platforms")
        return PluginParameter(
            name=name,
            type=str(entry["type"]),
            description=str(entry["description"]),
            platforms=tuple(str(platform) for platform in platforms) if platforms is not None else None,
            required=bool(entry.get("required", False)),
            has_default="default" in entry,
            default=entry.get("default"),
            environment=str(entry["environment"]) if entry.get("secret") else None,
            engine=bool(entry.get("engine", False)),
        )

    @property
    def secret(self) -> bool:
        return self.environment is not None

    def secret_value(self, name: str, plugin: str, environment: Mapping[str, str]) -> str | None:
        """The value of a secret parameter that the environment holds, or None for an optional one that it lacks, which fails for a required one that it lacks."""
        assert self.environment is not None
        value = environment.get(self.environment)
        if value:
            return value
        if self.required:
            raise self.missing(name, plugin)
        return None

    def missing(self, name: str, plugin: str) -> InvalidManifestError:
        """The error of a required secret parameter whose environment variable is not set."""
        return InvalidManifestError(
            f'The secret parameter "{name}" of the plugin "{plugin}" takes its value from the environment variable "{self.environment}", which is not set. Set it before you run the command.'
        )

    def accepts(self, value: object) -> bool:
        return PluginParameter.CHECKS[self.type](value)

    def applies_to(self, platform: str) -> bool:
        return self.platforms is None or platform in self.platforms

    @property
    def type_words(self) -> str:
        return PluginParameter.TYPE_WORDS[self.type]
