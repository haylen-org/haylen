from collections.abc import Iterable

from jsonschema.exceptions import SchemaError

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_manifest import AppManifest
from haylen.model.plugin_manifest import PluginManifest


class PluginSections:
    """The sections of `haylen.json` that the plugins of an app read. The schema of `haylen.json` takes any key in camelCase besides its own, so the resolution tells each other key apart: a section that exactly one plugin of the app declares in the `sections` of its `plugin.json`, which its schema checks, or a key that nothing reads, which fails."""

    @staticmethod
    def check(app: AppManifest, plugins: Iterable[PluginManifest]) -> None:
        own = frozenset(SchemaValidator.read("haylen.schema.json")["properties"])
        owners: dict[str, PluginManifest] = {}
        for plugin in plugins:
            origin = Repository.shown(plugin.folder / PluginManifest.FILE)
            for name, schema in plugin.sections.items():
                if name in own:
                    raise InvalidManifestError(
                        f'The plugin "{plugin.id}" declares the section "{name}" in `{origin}`, which is a key of Haylen in "haylen.json". Give the section another name, such as one after the plugin.',
                        origin=origin,
                    )
                if name in owners:
                    raise InvalidManifestError(
                        f'The plugins "{owners[name].id}" and "{plugin.id}" both declare the section "{name}" of "haylen.json". Keep only one of them, or rename the section in one.', origin=origin
                    )
                owners[name] = plugin
                try:
                    SchemaValidator(schema)
                except SchemaError as error:
                    place = ".".join(str(part) for part in (name, *error.path))
                    raise InvalidManifestError(
                        f'The schema of the section "{name}" of `{origin}` is no valid JSON Schema of the draft 2020-12 at "sections.{place}". Fix the schema of the section.', origin=origin
                    ) from None

        problems = []
        document = Frozen.thaw(app.document)
        for key in document:
            if key in own:
                continue
            if key not in owners:
                problems.append(f'The key "{key}" is no key of Haylen and no section of a plugin of the app. Remove it, or add the plugin that reads it to "plugins".')
                continue
            checked = SchemaValidator({"type": "object", "properties": {key: owners[key].sections[key]}})
            problems += [f'{problem} The plugin "{owners[key].id}" reads the section "{key}".' for problem in checked.problems(document)]
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The file `{app.origin}` has these problems:\n{lines}", origin=app.origin)
