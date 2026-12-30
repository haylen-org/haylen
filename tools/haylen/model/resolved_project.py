from collections.abc import Mapping
from dataclasses import dataclass

from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.configuration import Configuration
from haylen.model.core_contributions import CoreContributions
from haylen.model.engine_part import EnginePart
from haylen.model.evaluated_condition import EvaluatedCondition
from haylen.model.merged_contribution import MergedContribution
from haylen.model.native_library import NativeLibrary
from haylen.model.package_layout import PackageLayout
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.model.resolved_value import ResolvedValue
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target


@dataclass(frozen=True)
class ResolvedProject:
    """Everything one effective target builds, resolved once from `haylen.json` and the plugins and never changed: the app, the target of its one architecture with the oldest system version that the resolution settled, the SDK slice, the plugins in load order with their parameters, the merged contributions, the conditions of the contributions of the plugins with their results, the settings of the app for the platform, the native libraries, the engine parts of the plugins, the optional built-in plugins of the engine that the program links, the permissions and the oldest system version. Backends consume it and never resolve plugins again. Its paths name inputs that may change, so a backend detects changes before it reuses a preparation."""

    app: AppManifest
    package: PackageLayout
    target: Target
    platform: str
    engine_configuration: Configuration
    sdk: SelectedSdk
    plugins: tuple[ResolvedPlugin, ...]
    contributions: tuple[MergedContribution, ...]
    conditions: tuple[EvaluatedCondition, ...]
    settings: Mapping[str, Mapping[str, object]]
    defaulted_settings: Mapping[str, frozenset[str]]
    native_libraries: tuple[NativeLibrary, ...]
    engine_parts: tuple[EnginePart, ...]
    built_in_plugins: tuple[BuiltInPlugins.Plugin, ...]
    permissions: Mapping[str, str]
    minimum_system_version: ResolvedValue

    def readings(self) -> tuple[EnvironmentValues.Reading, ...]:
        """The environment variables that `haylen.json` and the `plugin.json` of the plugins read for this target, in the order of the files, without those of other platforms and of defaults that the app overrides."""
        plugins = {plugin.id: plugin for plugin in self.plugins}
        read = []
        for reading in self.app.readings:
            path = reading.path
            if path[0] == "platforms" and path[1] not in self.settings:
                continue
            parameter = plugins[path[1]].manifest.parameters.get(path[3]) if AppManifest.is_parameter(path) and path[1] in plugins else None
            if parameter is None or parameter.applies_to(self.platform):
                read.append(reading)
        for plugin in self.plugins:
            for reading in plugin.manifest.readings:
                section, name = reading.path[0], reading.path[1] if len(reading.path) > 1 else None
                if section == "parameters" and (name in plugin.reference.parameters or not plugin.manifest.parameters[name].applies_to(self.platform)):
                    continue
                if section == "contributions" and not plugin.manifest.contributions[name].applies_to(self.platform):
                    continue
                read.append(reading)
        return tuple(read)

    def of_type(self, name: str) -> tuple[MergedContribution, ...]:
        """Returns the merged contributions of a type, in the order their first owner gave them."""
        return tuple(contribution for contribution in self.contributions if contribution.type == name)

    def development_environment(self) -> dict[str, str]:
        """The variables of the environment that the `developmentEnvironment` contributions of the plugins give the process of the app in its Debug runs, by name."""
        merged = self.of_type(CoreContributions.DEVELOPMENT_ENVIRONMENT)
        return {name: str(value) for contribution in merged for name, value in contribution.fields.items()}

    def setting(self, section: str, key: str, default: object = None) -> object:
        """Returns a setting of a section of `platforms` in `haylen.json` that applies to this target."""
        return self.settings.get(section, {}).get(key, default)

    def setting_origin(self, section: str, key: str) -> str:
        """Where a setting comes from: the key of `haylen.json` that gives it, or the default of the backend for a setting that the app leaves out."""
        if key in self.defaulted_settings.get(section, frozenset()):
            return f"the default of the backend, since {self.app.origin} sets no platforms.{section}.{key}"
        return f"{self.app.origin} at platforms.{section}.{key}"

    def setting_origins(self) -> dict[str, dict[str, dict[str, object]]]:
        """The settings of the sections of `platforms` that apply to this target, each with its value and where it comes from, which `project inspect` shows."""
        return {section: {key: {"value": Frozen.thaw(value), "origin": self.setting_origin(section, key)} for key, value in values.items()} for section, values in self.settings.items()}

    def require_xr_runtime(self, runtime: str, key: str) -> None:
        """Fails when the slice of the SDK of the target compiles no XR runtime of that name, which a key of the `xr` section of `haylen.json` turns on, and names the command that builds the SDK again."""
        if runtime in self.sdk.slice.xr_runtimes:
            return
        build = f"haylen sdk build --target {self.target.name} --config {self.engine_configuration.value}"
        raise IncompatibleSdkError(
            f'The SDK `{Repository.shown(self.sdk.manifest.folder)}` holds no XR runtime "{runtime}" for "{self.target.name}", which "{key}" of `{self.app.origin}` turns on. Build the SDK again with "{build}".',
            origin=self.app.origin,
        )

    def describe(self) -> dict[str, object]:
        return {
            "target": self.target.describe(),
            "platform": self.platform,
            "kind": self.app.kind_name,
            "engineConfiguration": self.engine_configuration.value,
            "sdk": self.sdk.describe(),
            "minimumSystemVersion": self.minimum_system_version.describe(),
            "plugins": [plugin.describe() for plugin in self.plugins],
            "contributions": [contribution.describe() for contribution in self.contributions],
            "conditions": [condition.describe() for condition in self.conditions],
            "settings": self.setting_origins(),
            "nativeLibraries": [{"name": library.name, "owner": library.owner, "static": library.static} for library in self.native_libraries],
            "engineParts": [
                {"plugin": part.id, "entry": part.entry, "processEntry": part.process_entry, "chooses": list(part.chooses), "prebuilt": [library.text for library in part.slices]}
                for part in self.engine_parts
            ],
            "builtInPlugins": [plugin.id for plugin in self.built_in_plugins],
            "permissions": dict(self.permissions),
            "environment": [reading.describe() for reading in self.readings()],
        }
