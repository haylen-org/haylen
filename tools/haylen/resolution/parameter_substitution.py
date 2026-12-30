import json
import re
from collections.abc import Mapping

from haylen.core.environment_values import EnvironmentValues
from haylen.core.frozen import Frozen
from haylen.model.plugin_manifest import PluginManifest


class ParameterSubstitution:
    """Replaces the placeholders `${name}` of the values of contributions with the values of the parameters. A text that is only a placeholder takes the value with its type, a placeholder inside longer text inserts the value as text, and a key or an item whose placeholders name a parameter without a value is left out. The environment variables `$ENV{NAME}` of the values join in the same pass, so neither the value of a parameter nor the one of a variable is read again."""

    MISSING = object()
    # A variable of the environment or its literal text, or a placeholder of a parameter.
    TOKEN = re.compile(rf"(?P<variable>{EnvironmentValues.FORM.pattern})|(?P<parameter>{PluginManifest.PLACEHOLDER.pattern})")

    @staticmethod
    def apply(value: object, values: Mapping[str, object], environment: EnvironmentValues) -> object:
        substituted = ParameterSubstitution.substitute(value, values, environment)
        return None if substituted is ParameterSubstitution.MISSING else Frozen.freeze(substituted)

    @staticmethod
    def substitute(value: object, values: Mapping[str, object], environment: EnvironmentValues) -> object:
        if isinstance(value, str):
            names = PluginManifest.PLACEHOLDER.findall(value)
            if not all(name in values for name in names):
                return ParameterSubstitution.MISSING
            whole = PluginManifest.PLACEHOLDER.fullmatch(value)
            if whole:
                return Frozen.thaw(values[whole[1]])
            if EnvironmentValues.whole(value) is not None:
                return environment.text(value)
            return ParameterSubstitution.TOKEN.sub(lambda match: ParameterSubstitution.token(match, values, environment), value)

        if isinstance(value, Mapping):
            substituted = {}
            for key, item in value.items():
                new_key = ParameterSubstitution.substitute(key, values, environment)
                new_item = ParameterSubstitution.substitute(item, values, environment)
                if new_key is not ParameterSubstitution.MISSING and new_item is not ParameterSubstitution.MISSING:
                    substituted[str(new_key)] = new_item
            return substituted

        if isinstance(value, tuple | list):
            items = (ParameterSubstitution.substitute(item, values, environment) for item in value)
            return [item for item in items if item is not ParameterSubstitution.MISSING]
        return value

    @staticmethod
    def token(match: re.Match[str], values: Mapping[str, object], environment: EnvironmentValues) -> str:
        """The text that a token of a value becomes."""
        if match["variable"] is not None:
            return environment.text(match["variable"])
        return ParameterSubstitution.text(values[match["parameter"][2:-1]])

    @staticmethod
    def text(value: object) -> str:
        return value if isinstance(value, str) else json.dumps(Frozen.thaw(value))
