import dataclasses
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from types import MappingProxyType

from haylen.contract.contract_description import ContractDescription
from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.contribution import Contribution
from haylen.model.contribution_type import ContributionType
from haylen.model.evaluated_condition import EvaluatedCondition
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_parameter import PluginParameter
from haylen.model.plugin_reference import PluginReference
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.resolution.parameter_substitution import ParameterSubstitution
from haylen.resolution.plugin_settings import PluginSettings
from haylen.resolution.plugin_source import PluginSource


class PluginResolver:
    """Resolves the plugins of an app once: it loads every plugin that `haylen.json` lists, checks their ids, the version of the plugin contract they were written for, their dependencies with their versions and their permissions, and orders them so every plugin follows the plugins it depends on and otherwise keeps the order of `haylen.json`. For each platform it then checks that every plugin supports it, applies the parameters, keeps the contributions whose conditions hold and checks every contribution against the type that a backend declares for the platform."""

    @dataclass(frozen=True)
    class Platform:
        """The plugins of an app for one platform, in load order, with their contributions for it and the parameters substituted, and the conditions of the contributions with their results."""

        plugins: tuple[ResolvedPlugin, ...]
        contributions: tuple[Contribution, ...]
        conditions: tuple[EvaluatedCondition, ...]

    def __init__(self, app: AppManifest, source: PluginSource) -> None:
        self.app = app
        self.source = source
        self.validators: dict[str, SchemaValidator] = {}
        self.contract = ContractDescription.recorded_version(Repository.ENGINE / "contract")

    def load(self, configuration: Configuration) -> tuple[tuple[PluginReference, PluginManifest], ...]:
        """Loads and checks every plugin of the app, and returns them in load order with their references, or fails with every problem at once."""
        problems: list[str] = []
        loaded: dict[str, tuple[PluginReference, PluginManifest]] = {}
        for reference in self.app.plugins:
            try:
                manifest = PluginManifest.load(self.source.folder(reference, configuration), self.app.values.environment)
            except HaylenError as error:
                problems.append(error.message)
                continue
            if manifest.id != reference.id:
                problems.append(f'The key "plugins.{reference.id}" names `{manifest.origin}`, whose id is "{manifest.id}". List the plugin under the id of its "{PluginManifest.FILE}".')
                continue
            problem = manifest.contract_problem(self.contract)
            if problem is not None:
                problems.append(problem)
                continue
            written = [name for name in reference.parameters if name in manifest.secrets and EnvironmentValues.whole(reference.parameters[name]) is None]
            if written:
                problems += [
                    f'The key "plugins.{reference.id}.parameters.{name}" holds the value of the secret parameter "{name}". Write "$ENV{{NAME}}" there with the name of an environment variable of your choice, and set that variable to the value.'
                    for name in written
                ]
                continue
            loaded[reference.id] = (self.settled(reference, manifest), manifest)

        for _, manifest in loaded.values():
            for dependency, version in manifest.dependencies.items():
                if dependency not in loaded:
                    problems.append(f'The plugin "{manifest.id}" depends on the plugin "{dependency}", which `{self.app.origin}` does not list.')
                elif not version.accepts(loaded[dependency][1].version):
                    problems.append(
                        f'The plugin "{manifest.id}" needs the plugin "{dependency}" {version.text} or a newer version of the same major version, and the app lists {loaded[dependency][1].version.text}.'
                    )
        problems += PluginResolver.permission_conflicts([manifest for _, manifest in loaded.values()])
        if problems:
            lines = "\n".join(f"  {line}" for problem in problems for line in problem.splitlines())
            raise InvalidManifestError(f"The plugins of `{self.app.origin}` have these problems:\n{lines}", origin=self.app.origin)
        return PluginResolver.ordered(loaded)

    def settled(self, reference: PluginReference, manifest: PluginManifest) -> PluginReference:
        """Returns the entry of a plugin with the values of the variables that its parameters and settings name, in the types that `plugin.json` gives them, where a secret parameter keeps its text and never shows its value."""
        parameters = {}
        for name, value in reference.parameters.items():
            parameter = manifest.parameters.get(name)
            known = value if name in manifest.secrets else self.app.values.fill(Frozen.thaw(value))
            parameters[name] = known if parameter is None else PluginParameter.typed(known, parameter.type)
        settings = Frozen.thaw(reference.settings)
        if settings is not None and manifest.settings is not None:
            settings = EnvironmentValues.typed(settings, PluginSettings.validator(manifest))
        return dataclasses.replace(reference, parameters=Frozen.freeze(parameters), settings=Frozen.freeze(settings))

    @staticmethod
    def packaged(app: AppManifest, loaded: Sequence[tuple[PluginReference, PluginManifest]]) -> AppManifest:
        """Returns the app with the entries of its loaded plugins, whose document holds no secret, as the package carries it."""
        entries = {reference.id: reference for reference, _ in loaded}
        return app.settled([entries[plugin.id] for plugin in app.plugins], {manifest.id: manifest.secrets for _, manifest in loaded})

    @staticmethod
    def ordered(loaded: Mapping[str, tuple[PluginReference, PluginManifest]]) -> tuple[tuple[PluginReference, PluginManifest], ...]:
        ordered: list[str] = []
        for identifier in loaded:
            PluginResolver.visit(identifier, loaded, ordered, [])
        return tuple(loaded[identifier] for identifier in ordered)

    @staticmethod
    def visit(identifier: str, loaded: Mapping[str, tuple[PluginReference, PluginManifest]], ordered: list[str], visiting: list[str]) -> None:
        """Appends a plugin to the order after the plugins it depends on, and fails on plugins that depend on each other in a cycle."""
        if identifier in ordered:
            return
        if identifier in visiting:
            cycle = ", ".join(f'"{name}"' for name in visiting[visiting.index(identifier) :])
            raise InvalidManifestError(f"The plugins {cycle} depend on each other in a cycle.")

        visiting.append(identifier)
        for dependency in loaded[identifier][1].dependencies:
            PluginResolver.visit(dependency, loaded, ordered, visiting)
        visiting.pop()
        ordered.append(identifier)

    @staticmethod
    def permission_conflicts(manifests: list[PluginManifest]) -> list[str]:
        owners: dict[str, list[str]] = {}
        for manifest in manifests:
            for permission in manifest.permissions:
                owners.setdefault(permission, []).append(manifest.id)
        return [
            f'The plugins {SchemaValidator.choices(names, "and")} declare the permission "{permission}", which one plugin of an app owns.' for permission, names in owners.items() if len(names) > 1
        ]

    def for_platform(
        self, loaded: tuple[tuple[PluginReference, PluginManifest], ...], platform: str, types: Mapping[str, ContributionType], reads: Mapping[str, frozenset[str]]
    ) -> PluginResolver.Platform:
        """Resolves the plugins for one platform, where the backend of the build reads the parts of plugins that `reads` names with their platforms, or fails with every problem: a plugin that does not support it, a parameter value that is missing or of the wrong type, and a contribution of a type that no backend of the platform reads or whose fields its type refuses. A contribution whose condition does not hold stays out, while its type is still checked."""
        problems: list[str] = []
        plugins: list[ResolvedPlugin] = []
        contributions: list[Contribution] = []
        conditions: list[EvaluatedCondition] = []
        for reference, manifest in loaded:
            if not manifest.supports(platform):
                supported = SchemaValidator.choices(sorted(manifest.platforms), "and")
                problems.append(f'The plugin "{manifest.id}" does not support "{platform}". It supports {supported}, so remove it from the app to build for "{platform}".')
                continue
            values, found = self.parameter_values(reference, manifest, platform)
            problems += found
            parts = {name: part for name, part in manifest.parts.items() if part.native and part.names(platform) and platform in reads.get(name, frozenset())}
            plugins.append(ResolvedPlugin(manifest, reference, Frozen.freeze(values), MappingProxyType(parts)))
            for contribution in manifest.contributions:
                if not contribution.applies_to(platform):
                    continue
                kind = PluginResolver.type_of(contribution, platform, types, problems)
                if kind is None:
                    continue
                if contribution.when is not None:
                    holds = contribution.when.holds(values)
                    conditions.append(EvaluatedCondition(contribution.type, manifest.id, contribution.origin, contribution.when, holds))
                    if not holds:
                        continue
                contributions.append(self.contribution(contribution, kind, values, manifest, platform, problems))

        if problems:
            lines = "\n".join(f"  {line}" for problem in problems for line in problem.splitlines())
            raise UnsupportedTargetError(f'The plugins of `{self.app.origin}` cannot build for "{platform}":\n{lines}', origin=self.app.origin)
        return PluginResolver.Platform(tuple(plugins), tuple(contributions), tuple(conditions))

    def parameter_values(self, reference: PluginReference, manifest: PluginManifest, platform: str) -> tuple[dict[str, object], list[str]]:
        """Checks the values that `haylen.json` gives a plugin and returns the ones that apply to a platform with the defaults applied."""
        key = f"plugins.{manifest.id}.parameters"
        unknown = [name for name in reference.parameters if name not in manifest.parameters]
        settings = PluginSettings.names(manifest)
        problems = [
            f'The key "{key}.{name}" is a setting of the plugin "{manifest.id}". Move it to "plugins.{manifest.id}.settings.{name}".'
            if name in settings
            else f'The key "{key}.{name}" is no parameter of the plugin "{manifest.id}".'
            for name in unknown
        ]
        values: dict[str, object] = {}
        for name, parameter in manifest.parameters.items():
            if not parameter.applies_to(platform):
                continue
            value = parameter.given(reference.parameters)
            if parameter.secret:
                if value is None and parameter.required:
                    problems.append(
                        f'The key "{key}.{name}" needs a value to build for "{platform}". Write "$ENV{{NAME}}" there with the name of the environment variable that holds the secret. {parameter.description}'
                    )
                continue
            own = name in reference.parameters
            if not own and isinstance(value, EnvironmentValues.Pending) and not parameter.required:
                continue
            missing = self.app.values.problems(value, ("plugins", manifest.id, "parameters", name)) if own else manifest.values.problems(value, ("parameters", name, "default"))
            if missing:
                problems += missing
                continue
            if value is None or (value == "" and parameter.required):
                if parameter.required:
                    problems.append(f'The key "{key}.{name}" needs a value to build for "{platform}". {parameter.description}')
                continue
            if not parameter.accepts(value):
                problems.append(f'The key "{key}.{name}" must be {parameter.type_words}.')
            elif parameter.type == "file" and not (self.app.folder / str(value)).is_file():
                problems.append(f'The key "{key}.{name}" names "{value}", which is no file of the app folder.')
            else:
                values[name] = value
        return values, problems

    @staticmethod
    def type_of(contribution: Contribution, platform: str, types: Mapping[str, ContributionType], problems: list[str]) -> ContributionType | None:
        """Returns the type that a backend of the platform declares for a contribution, or nothing with the problem that names the types of the platform."""
        kind = types.get(contribution.type)
        if kind is None:
            known = SchemaValidator.choices(sorted(types)) if types else "none"
            problems.append(f'The contribution "{contribution.type}" at `{contribution.origin}` is of a type that no backend of "{platform}" reads. The types of "{platform}" are {known}.')
        return kind

    def contribution(self, contribution: Contribution, kind: ContributionType, values: Mapping[str, object], manifest: PluginManifest, platform: str, problems: list[str]) -> Contribution:
        missing = manifest.values.problems(contribution.fields, ("contributions", manifest.contributions.index(contribution)))
        if missing:
            problems += missing
            return contribution
        validator = self.validators.setdefault(kind.name, SchemaValidator(kind.schema))
        fields = Frozen.freeze(EnvironmentValues.typed(Frozen.thaw(ParameterSubstitution.apply(contribution.fields, values, manifest.values)), validator))
        for problem in validator.problems(Frozen.thaw(fields)):
            problems.append(f"The contribution at `{contribution.origin}` has a problem: {problem}")
        return Contribution(contribution.type, (platform,), fields, manifest.id, contribution.origin, contribution.folder, None)
