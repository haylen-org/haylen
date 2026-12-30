from collections.abc import Iterable, Mapping

from jsonschema.exceptions import SchemaError

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_manifest import AppManifest
from haylen.model.plugin_manifest import PluginManifest


class PluginSettings:
    """The settings that an app gives its plugins, the `settings` of an entry of `plugins` in `haylen.json`, each checked with the JSON Schema that the `settings` of the `plugin.json` of the plugin hold."""

    @staticmethod
    def check(app: AppManifest, plugins: Iterable[PluginManifest]) -> None:
        given = {reference.id: reference.settings for reference in app.plugins}
        problems = []
        for plugin in plugins:
            settings = given.get(plugin.id)
            misplaced = PluginSettings.parameters_among(plugin, settings)
            if misplaced:
                problems += [f'The key "plugins.{plugin.id}.settings.{name}" is a parameter of the plugin "{plugin.id}". Move it to "plugins.{plugin.id}.parameters.{name}".' for name in misplaced]
                continue
            if plugin.settings is None:
                if settings is not None:
                    problems.append(f'The key "plugins.{plugin.id}.settings" gives settings to the plugin "{plugin.id}", which reads none. Remove the key.')
                continue

            PluginSettings.validator(plugin)
            # An app that gives none is checked as one that gives an empty object, so a setting that the plugin requires is never missing in silence.
            checked = SchemaValidator({"type": "object", "properties": {"plugins": {"type": "object", "properties": {plugin.id: {"type": "object", "properties": {"settings": plugin.settings}}}}}})
            problems += checked.problems({"plugins": {plugin.id: {"settings": Frozen.thaw(settings or {})}}})
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The file `{app.origin}` has these problems:\n{lines}", origin=app.origin)

    @staticmethod
    def validator(plugin: PluginManifest) -> SchemaValidator:
        """The validator of the settings of a plugin that has a schema of them."""
        assert plugin.settings is not None
        origin = Repository.shown(plugin.folder / PluginManifest.FILE)
        try:
            return SchemaValidator(plugin.settings)
        except SchemaError as error:
            place = ".".join(str(part) for part in ("settings", *error.path))
            raise InvalidManifestError(f'The settings of `{origin}` are no valid JSON Schema of the draft 2020-12 at "{place}". Fix the schema.', origin=origin) from None

    @staticmethod
    def names(plugin: PluginManifest) -> frozenset[str]:
        """The keys that the schema of the settings of a plugin describes."""
        return frozenset((plugin.settings or {}).get("properties", {}))

    @staticmethod
    def parameters_among(plugin: PluginManifest, settings: Mapping[str, object] | None) -> list[str]:
        """The keys of the settings that an app gave which are parameters of the plugin and no settings of it."""
        return [name for name in settings or {} if name in plugin.parameters and name not in PluginSettings.names(plugin)]
