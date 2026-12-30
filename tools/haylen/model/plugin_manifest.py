import json
import os
import re
from collections.abc import Mapping
from dataclasses import dataclass, field
from pathlib import Path
from types import MappingProxyType

from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.folders import Folders
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.core.version import Version
from haylen.model.contribution import Contribution
from haylen.model.contribution_condition import ContributionCondition
from haylen.model.native_library import NativeLibrary
from haylen.model.plugin_parameter import PluginParameter
from haylen.model.plugin_part import PluginPart
from haylen.model.product_folders import ProductFolders


@dataclass(frozen=True)
class PluginManifest:
    """The `plugin.json` of a plugin folder, read and checked once: the oldest version of the plugin contract it was written for, its identity, the platforms it supports, its parts, its native libraries, which Lua loads with `native.load`, the plugins it depends on, the permissions it owns, its parameters and its typed contributions. The engine reads its version, its dependencies and the defaults of its parameters from the package."""

    FILE = "plugin.json"
    # A placeholder of a parameter in a value of a contribution. Build settings such as `$(NAME)` and shell expansions such as `${BUILD_DIR%/Build/*}` are no placeholders.
    PLACEHOLDER = re.compile(r"\$\{([a-z][A-Za-z0-9]*)\}")

    folder: Path
    contract: int
    id: str
    name: str
    version: Version
    description: str
    platforms: tuple[str, ...]
    parts: Mapping[str, PluginPart]
    native: tuple[NativeLibrary, ...]
    dependencies: Mapping[str, Version]
    permissions: tuple[str, ...]
    parameters: Mapping[str, PluginParameter]
    contributions: tuple[Contribution, ...]
    # The JSON Schema of the settings that an app gives the plugin in its entry of `haylen.json`, or none for a plugin that reads none.
    settings: Mapping[str, object] | None
    # The environment that the texts with `$ENV{NAME}` read, and every variable that the file reads.
    values: EnvironmentValues = field(default_factory=lambda: EnvironmentValues({}, PluginManifest.FILE), compare=False, repr=False)
    readings: tuple[EnvironmentValues.Reading, ...] = ()
    # The document with the values of the variables, for the copy that the package carries.
    document: Mapping[str, object] = field(default_factory=dict, compare=False, repr=False)

    @staticmethod
    def load(folder: Path, environment: Mapping[str, str] = os.environ) -> PluginManifest:
        """Reads `plugin.json` of a plugin folder with the values of the variables of `environment` that its texts name, and fails with every problem it has. The defaults of the parameters and the contributions wait for the build that reads them, so a variable that only they name may be missing."""
        path = folder / PluginManifest.FILE
        origin = Repository.shown(path)
        try:
            document = json.loads(path.read_text(encoding="utf-8"))
        except UnicodeDecodeError:
            raise InvalidManifestError(f"The file `{origin}` is not text in UTF-8. Save it with that encoding.", origin=origin) from None
        except json.JSONDecodeError as error:
            raise InvalidManifestError(f"The file `{origin}` is not JSON: {error.msg} at line {error.lineno}, column {error.colno}.", origin=origin) from None
        values = EnvironmentValues(environment, origin)
        written = document
        values.check(document)
        validator = SchemaValidator.of("plugin.schema.json")
        secrets = {name for name, entry in PluginManifest.entries(written) if entry.get("secret") is True}
        document = values.typed(values.settle(document, lambda path: PluginManifest.waits(path, secrets)), validator)
        validator.require(document, origin, EnvironmentValues.Pending)
        values.require(document, lambda path: path[0] in ("parameters", "contributions"))

        parts = {name: PluginManifest.part(name, entry) for name, entry in document.get("parts", {}).items()}
        native = tuple(NativeLibrary.parse(name, entry, folder, document["id"], origin) for name, entry in document.get("native", {}).items())
        parameters = {
            name: PluginParameter.parse(name, entry, any(EnvironmentValues.names(text) for _, text in EnvironmentValues.texts(written["parameters"][name].get("default"))))
            for name, entry in document.get("parameters", {}).items()
        }
        contributions = tuple(PluginManifest.contribution(document["id"], entry, origin, folder) for entry in document.get("contributions", []))
        manifest = PluginManifest(
            folder=folder.resolve(),
            contract=document["contract"],
            id=document["id"],
            name=document["name"],
            version=Version.parse(document["version"]),
            description=document["description"],
            platforms=tuple(document["platforms"]),
            parts=MappingProxyType(parts),
            native=native,
            dependencies=Frozen.freeze({identifier: Version.parse(version) for identifier, version in document.get("dependencies", {}).items()}),
            permissions=tuple(document.get("permissions", ())),
            parameters=Frozen.freeze(parameters),
            contributions=contributions,
            settings=Frozen.freeze(document["settings"]) if "settings" in document else None,
            values=values,
            readings=values.readings(written),
            document=Frozen.freeze(document),
        )
        problems = manifest.problems()
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The file `{origin}` has these problems:\n{lines}", origin=origin)
        return manifest

    @staticmethod
    def entries(document: object) -> tuple[tuple[str, Mapping[str, object]], ...]:
        """The parameters of a document that no schema checked yet, by name."""
        parameters = document.get("parameters") if isinstance(document, Mapping) else None
        return tuple((name, entry) for name, entry in parameters.items() if isinstance(entry, Mapping)) if isinstance(parameters, Mapping) else ()

    @staticmethod
    def waits(path: tuple[object, ...], secrets: set[str]) -> bool:
        """Whether a text waits for the build that reads it: the default of a secret parameter, which only the parts that take it receive, and the fields of a contribution, which take the parameters of the plugin in the same pass."""
        if path[0] == "parameters":
            return len(path) > 1 and path[1] in secrets
        return path[0] == "contributions" and len(path) > 2 and path[2] not in ("type", "platforms", "when")

    def package_manifest(self, app: Path) -> Path:
        """Returns the `plugin.json` that the package of an app carries: the file of the plugin, or for one that reads environment variables a copy in the build folder of the app with their values, without the defaults of the secret parameters and what waits for a variable that this build does not read."""
        path = self.folder / PluginManifest.FILE
        if not self.readings and not EnvironmentValues.used(path.read_text(encoding="utf-8")):
            return path
        copy = ProductFolders.app_folder(app) / "plugins" / self.id / PluginManifest.FILE
        document = Frozen.thaw(self.document)
        for name, parameter in self.parameters.items():
            if parameter.secret:
                document["parameters"][name].pop("default", None)
            elif parameter.has_default:
                document["parameters"][name]["default"] = Frozen.thaw(parameter.default)
        carried = EnvironmentValues.escaped(EnvironmentValues.without_pending(self.values.fill(document)))
        Folders.write_changed(copy, json.dumps(carried, indent=4, ensure_ascii=False) + "\n")
        return copy

    @property
    def secrets(self) -> frozenset[str]:
        """The names of the secret parameters."""
        return frozenset(name for name, parameter in self.parameters.items() if parameter.secret)

    @staticmethod
    def part(name: str, entry: Mapping[str, object]) -> PluginPart:
        platforms = entry.get("platforms")
        fields = {key: value for key, value in entry.items() if key != "platforms"}
        return PluginPart(name, None if platforms is None else tuple(platforms), Frozen.freeze(fields))

    @staticmethod
    def contribution(owner: str, entry: Mapping[str, object], origin: str, folder: Path) -> Contribution:
        fields = {key: value for key, value in entry.items() if key not in ("type", "platforms", "when")}
        condition = entry.get("when")
        when = None if condition is None else ContributionCondition.parse(condition)
        return Contribution(str(entry["type"]), tuple(entry["platforms"]), Frozen.freeze(fields), owner, origin, folder.resolve(), when)

    @property
    def entry(self) -> str:
        """The entry of the plugin contract that the engine part of the plugin exports for its plugin of the engine scope, `haylen_plugin_` and the id with underscores."""
        return "haylen_plugin_" + self.id.replace("-", "_")

    @property
    def process_entry(self) -> str:
        """The entry of the plugin contract that the engine part of the plugin exports for its plugin of the process scope, the entry of the engine scope followed by `_process`."""
        return self.entry + "_process"

    @property
    def engine_entries(self) -> tuple[str, ...]:
        """The entries that the engine part of the plugin names, the one of the engine scope first, or none for a plugin without an engine part."""
        engine = self.parts.get(PluginPart.ENGINE)
        if engine is None:
            return ()
        return tuple(str(engine.field(key)) for key in ("entry", "processEntry") if engine.field(key) is not None)

    def contract_problem(self, engine: int) -> str | None:
        """The sentence that refuses the plugin when it was written for a newer version of the plugin contract than the one of the engine, with both versions, or nothing when the engine serves it."""
        if self.contract <= engine:
            return None
        return (
            f'The plugin "{self.id}" was written for version {self.contract} of the plugin contract, and this Haylen has version {engine}. Update Haylen, or take a version of the plugin for this one.'
        )

    @property
    def origin(self) -> str:
        return Repository.shown(self.folder / PluginManifest.FILE)

    def problems(self) -> list[str]:
        """Checks what the schema cannot: the platforms of parameters, parts and contributions, the defaults, the placeholders, the conditions of contributions, the Lua API of the Lua part and the dependencies."""
        problems: list[str] = []
        for parameter in self.parameters.values():
            problems += self.outside(f'The parameter "{parameter.name}"', parameter.platforms or ())
            if parameter.secret and parameter.has_default and EnvironmentValues.whole(parameter.default) is None:
                problems.append(
                    f'The default of the secret parameter "{parameter.name}" holds a value. Write "$ENV{{NAME}}" with the name of an environment variable, which gives the secret to the build.'
                )
            elif parameter.has_default and not isinstance(parameter.default, EnvironmentValues.Pending) and not parameter.accepts(parameter.default):
                problems.append(f'The default of the parameter "{parameter.name}" must be {parameter.type_words}.')
            if parameter.required and parameter.has_default and not parameter.environment_default:
                problems.append(f'The parameter "{parameter.name}" is required, so it has no default.')

        for part in self.parts.values():
            problems += self.outside(f'The part "{part.name}" of "parts"', part.platforms or ())
        engine = self.parts.get(PluginPart.ENGINE)
        for key, expected in (("entry", self.entry), ("processEntry", self.process_entry)):
            named = None if engine is None else engine.field(key)
            if named is not None and named != expected:
                problems.append(f'The part "engine" of "parts" names the entry "{named}" in "{key}", and that entry of the plugin "{self.id}" is "{expected}".')
        for library in self.native:
            problems += self.outside(f'The native library "{library.name}" of "native"', library.platforms)
        has_api = (self.folder / "source" / "init.lua").is_file()
        has_file = (self.folder / "source" / "plugin.lua").is_file()
        lua = self.parts.get(PluginPart.LUA)
        if lua is not None and not has_api and not has_file:
            problems.append('The part "lua" of "parts" names the Lua of the plugin, and the plugin folder has neither the Lua API "source/init.lua" nor the plugin file "source/plugin.lua".')
        for key in ("provides", "wraps", "contributes"):
            if lua is not None and lua.fields.get(key) and not has_file:
                problems.append(f'The part "lua" of "parts" declares what the plugin file gives in "{key}", and the plugin folder has no "source/plugin.lua". Add the plugin file.')
        if (has_api or has_file) and lua is None:
            problems.append('The plugin folder holds Lua in "source/init.lua" or "source/plugin.lua", and "parts" has no part "lua". Add "lua": {} to "parts".')

        for index, contribution in enumerate(self.contributions):
            problems += self.outside(f'Contribution {index + 1} of "contributions", of the type "{contribution.type}",', contribution.platforms)
            if contribution.when is not None:
                problems += contribution.when.problems(f'Contribution {index + 1} of "contributions"', self.parameters, contribution.platforms)
            for name in sorted(PluginManifest.placeholders(contribution.fields)):
                if name not in self.parameters:
                    problems.append(f'Contribution {index + 1} of "contributions" names the parameter "{name}" in "${{{name}}}", which "parameters" does not declare.')
                elif self.parameters[name].secret:
                    problems.append(
                        f'Contribution {index + 1} of "contributions" names the secret parameter "{name}" in "${{{name}}}", whose value never reaches a generated project. Read it in a tool extension or in the engine part of the plugin instead.'
                    )

        if self.id in self.dependencies:
            problems.append('The plugin depends on itself in "dependencies".')
        return problems

    def outside(self, subject: str, platforms: tuple[str, ...]) -> list[str]:
        """Names the platforms of a parameter, a part or a contribution that the platforms of the plugin leave out."""
        outside = sorted(set(platforms) - set(self.platforms))
        if not outside:
            return []
        return [f'{subject} names {SchemaValidator.choices(outside, "and")}, which "platforms" does not list.']

    @staticmethod
    def placeholders(value: object) -> set[str]:
        """Returns the parameters that the placeholders of a value name, in its texts and in the keys of its objects."""
        if isinstance(value, str):
            return set(PluginManifest.PLACEHOLDER.findall(value))
        if isinstance(value, Mapping):
            names: set[str] = set()
            for key, item in value.items():
                names |= PluginManifest.placeholders(key) | PluginManifest.placeholders(item)
            return names
        if isinstance(value, tuple):
            names = set()
            for item in value:
                names |= PluginManifest.placeholders(item)
            return names
        return set()

    def supports(self, platform: str) -> bool:
        return platform in self.platforms
