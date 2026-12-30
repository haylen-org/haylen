from collections.abc import Callable, Mapping
from dataclasses import dataclass
from typing import ClassVar

from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.invalid_manifest_error import InvalidManifestError


@dataclass(frozen=True)
class PluginParameter:
    """A value that an app gives a plugin in `haylen.json`, with its type, the platforms it applies to and its default. A `file` is a path relative to the app folder. The value of a secret parameter is `$ENV{NAME}` alone, in its default or in `haylen.json`, and the value of that environment variable reaches the tool extensions of the plugin, and its engine part, compiled into the program of the app and never into its package, when `engine` is true."""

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
    secret: bool = False
    engine: bool = False
    # Whether the default reads environment variables, so a required parameter may have one that the environment lacks.
    environment_default: bool = False

    @staticmethod
    def parse(name: str, entry: Mapping[str, object], environment_default: bool = False) -> PluginParameter:
        platforms = entry.get("platforms")
        return PluginParameter(
            name=name,
            type=str(entry["type"]),
            description=str(entry["description"]),
            platforms=tuple(str(platform) for platform in platforms) if platforms is not None else None,
            required=bool(entry.get("required", False)),
            has_default="default" in entry,
            default=PluginParameter.typed(entry.get("default"), str(entry["type"])),
            secret=bool(entry.get("secret", False)),
            engine=bool(entry.get("engine", False)),
            environment_default=environment_default,
        )

    @staticmethod
    def typed(value: object, kind: str) -> object:
        """Returns the number or the boolean of a value that an environment variable gave to a parameter of that type, or the value as it is."""
        if not isinstance(value, EnvironmentValues.Given) or kind not in ("number", "integer", "boolean"):
            return value
        converted = EnvironmentValues.converted(value, kind)
        return value if converted is None else converted

    def given(self, parameters: Mapping[str, object]) -> object:
        """The value that `haylen.json` gives the parameter in the parameters of its plugin, or its default, or none."""
        return parameters.get(self.name, self.default if self.has_default else None)

    def secret_value(self, plugin: str, parameters: Mapping[str, object], environment: Mapping[str, str]) -> str | None:
        """The value of a secret parameter for the parameters that `haylen.json` gives its plugin, or None for the default of an optional one whose variable the environment lacks, which fails for every other one that it lacks."""
        variable = EnvironmentValues.whole(self.given(parameters))
        value = environment.get(variable) if variable is not None else None
        if value:
            return value
        if self.required or self.name in parameters:
            raise PluginParameter.missing(self.name, plugin, variable)
        return None

    @staticmethod
    def missing(name: str, plugin: str, variable: str | None) -> InvalidManifestError:
        """The error of a secret parameter whose environment variable is not set."""
        return InvalidManifestError(
            f'The secret parameter "{name}" of the plugin "{plugin}" takes its value from the environment variable "{variable}", which is not set. Set it before you run the command.'
        )

    def accepts(self, value: object) -> bool:
        return PluginParameter.CHECKS[self.type](value)

    def applies_to(self, platform: str) -> bool:
        return self.platforms is None or platform in self.platforms

    @property
    def type_words(self) -> str:
        return PluginParameter.TYPE_WORDS[self.type]
