from collections.abc import Mapping
from dataclasses import dataclass

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.schema_validator import SchemaValidator
from haylen.model.plugin_reference import PluginReference


@dataclass(frozen=True)
class BuildProfile:
    """A build profile of the `profiles` of `haylen.json`, which every command that builds, runs, packages or inspects an app picks with `--profile`: the plugins it adds to the plugins of the app, the plugins it leaves out, the values it gives their parameters and the package formats it ships, such as the SDK of a store that only the build of that store carries. The plugins of the profile replace the `plugins` of the document that the package of the app carries, so the engine plays the plugins of the profile alone."""

    SECTION = "profiles"

    name: str
    formats: tuple[str, ...]
    # The ids of the plugins that the profile adds and of the plugins whose parameters it gives, which the origins of the resolved project name.
    added: frozenset[str]
    parameterized: frozenset[str]

    @staticmethod
    def check_all(document: Mapping[str, object], origin: str) -> None:
        """Fails on the first profile of the document that names a plugin it cannot add, remove or give parameters to, so a mistake in a profile shows in every command and not only in the builds of that profile."""
        for name in document.get(BuildProfile.SECTION, {}):
            BuildProfile.apply(document, name, origin)

    @staticmethod
    def apply(document: Mapping[str, object], name: str, origin: str) -> tuple[dict[str, object], BuildProfile]:
        """Returns the document of the app with the plugins of the profile and without the `profiles`, which the package carries, and the profile."""
        profiles = document.get(BuildProfile.SECTION, {})
        if name not in profiles:
            named = f"It names {SchemaValidator.choices(sorted(profiles), 'and')}." if profiles else 'It names no "profiles".'
            raise InvalidManifestError(f'The profile "{name}" is not one of the "profiles" of `{origin}`. {named}', origin=origin)

        profile = profiles[name]
        key = f"{BuildProfile.SECTION}.{name}"
        plugins = {identifier: dict(entry) for identifier, entry in document.get("plugins", {}).items()}
        for identifier in profile.get("removePlugins", ()):
            if identifier not in plugins:
                raise InvalidManifestError(f'The key "{key}.removePlugins" of `{origin}` names the plugin "{identifier}", which the "plugins" of the app do not list.', origin=origin)
            del plugins[identifier]

        added = profile.get("plugins", {})
        for identifier, entry in added.items():
            if identifier in plugins:
                raise InvalidManifestError(
                    f'The key "{key}.plugins" of `{origin}` adds the plugin "{identifier}", which the "plugins" of the app already list. Give its parameters in "{key}.parameters.{identifier}" instead.',
                    origin=origin,
                )
            plugins[identifier] = dict(entry)

        parameters = profile.get("parameters", {})
        for identifier, values in parameters.items():
            if identifier not in plugins:
                raise InvalidManifestError(
                    f'The key "{key}.parameters" of `{origin}` gives parameters to the plugin "{identifier}", which the profile does not build with. Add the plugin to "plugins" or to "{key}.plugins".',
                    origin=origin,
                )
            plugins[identifier]["parameters"] = {**plugins[identifier].get("parameters", {}), **values}

        effective = {entry: value for entry, value in document.items() if entry not in (BuildProfile.SECTION, "plugins")}
        if plugins:
            effective["plugins"] = plugins
        built = BuildProfile(name, tuple(profile.get("formats", ())), frozenset(added), frozenset(parameters))
        return effective, built

    def origin_of(self, identifier: str) -> str:
        """Names where the entry of a plugin of the profile comes from, as `project inspect` shows it."""
        listed = f'the profile "{self.name}"' if identifier in self.added else PluginReference.APP_ORIGIN
        if identifier in self.parameterized and identifier not in self.added:
            return f'{listed}, with parameters of the profile "{self.name}"'
        return listed
