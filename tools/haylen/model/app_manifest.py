import dataclasses
import json
import os
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field
from pathlib import Path

from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.folders import Folders
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.model.app_category import AppCategory
from haylen.model.app_identifier import AppIdentifier
from haylen.model.app_kind import AppKind
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.build_profile import BuildProfile
from haylen.model.cpp_sources import CppSources
from haylen.model.native_library import NativeLibrary
from haylen.model.plugin_reference import PluginReference
from haylen.model.product_folders import ProductFolders


@dataclass(frozen=True)
class AppManifest:
    """The `haylen.json` of an app, read and checked once against its schema: the identity of the app, its category, its kind, its C++ code, its native libraries, its plugins and the sections of its generated projects, with the plugins of the build profile that a command names. The engine reads the same file from the package. An app without an identifier takes the one that `AppIdentifier` generates, and a build of a profile takes the plugins of the profile, both of which the package carries in a copy of `haylen.json` in the build folder of the app, so the engine reads the same identity and plugins as the tooling, and the tooling never writes into the app folder."""

    FILE = "haylen.json"
    # The name and the version of an app that names none, the same ones that the engine reads from such a `haylen.json`, and the name in the one-word form of executables, files and packages.
    DEFAULT_NAME = "Haylen App"
    DEFAULT_SLUG = DEFAULT_NAME.lower().replace(" ", "-")
    DEFAULT_VERSION = "1.0.0"

    folder: Path
    document: Mapping[str, object]
    name: str
    identifier: str
    identifier_generated: bool
    version: str
    build: int
    category: AppCategory | None
    kind: AppKind
    cpp: CppSources | None
    native: tuple[NativeLibrary, ...]
    plugins: tuple[PluginReference, ...]
    platforms: Mapping[str, Mapping[str, object]]
    # What the app may not mean, which the pipeline of a command shows once.
    warnings: tuple[str, ...]
    # The build profile whose plugins the document holds, or none for the plugins of the app.
    profile: BuildProfile | None = None
    # The kind of the language runtime of a plugin that runs the app, such as `csharp`, or none for a Lua or a C++ app.
    runtime: str | None = None
    # The environment that the texts with `$ENV{NAME}` read, and every variable that the file reads.
    values: EnvironmentValues = field(default_factory=lambda: EnvironmentValues({}, AppManifest.FILE), compare=False, repr=False)
    readings: tuple[EnvironmentValues.Reading, ...] = ()

    @staticmethod
    def is_app(folder: Path) -> bool:
        return (folder / AppManifest.FILE).is_file()

    @staticmethod
    def write(folder: Path, document: Mapping[str, object]) -> None:
        """Writes the `haylen.json` of an app, the one writer of every command that edits it, with the indentation of the templates and the text of every language as it is."""
        (folder / AppManifest.FILE).write_text(json.dumps(document, indent=4, ensure_ascii=False) + "\n", encoding="utf-8")

    @staticmethod
    def load(folder: Path, profile: str | None = None, environment: Mapping[str, str] = os.environ, *, complete: bool = True) -> AppManifest:
        """Reads `haylen.json` of an app folder with the plugins of the build profile that `profile` names, or with the plugins of the app without one, with the values of the variables of `environment` that its texts name, and fails with every problem it has, each with its key. The parameters of the plugins wait for the manifests of the plugins, which say what is secret, and a variable that only a section of `platforms` or another profile reads may be missing until a build reads it. An app that a command only edits or lists is not `complete`, so any variable may be missing."""
        path = folder / AppManifest.FILE
        origin = Repository.shown(path)
        if not path.is_file():
            raise InvalidManifestError(f'The folder `{Repository.shown(folder)}` is not an app, because it holds no "{AppManifest.FILE}".', origin=origin)
        try:
            document = json.loads(path.read_text(encoding="utf-8"))
        except UnicodeDecodeError:
            raise InvalidManifestError(f"The file `{origin}` is not text in UTF-8. Save it with that encoding.", origin=origin) from None
        except json.JSONDecodeError as error:
            raise InvalidManifestError(f"The file `{origin}` is not JSON: {error.msg} at line {error.lineno}, column {error.colno}.", origin=origin) from None

        values = EnvironmentValues(environment, origin)
        written = document
        values.check(document)
        validator = SchemaValidator.of("haylen.schema.json")
        document = values.typed(values.settle(document, AppManifest.is_parameter), validator)
        validator.require(document, origin, EnvironmentValues.Pending)
        AssetProfiles.check(document, origin)
        BuildProfile.check_all(document, origin)
        built = None
        if profile is not None:
            document, built = BuildProfile.apply(document, profile, origin)
            written, _ = BuildProfile.apply(written, profile, origin)
        if complete:
            values.require(document, AppManifest.may_wait)
        # What an app that is not complete lacks counts as left out.
        known = document if complete else EnvironmentValues.without_pending(document)
        named = known.get("kind", AppKind.LUA.value)
        runtime = None if named in {kind.value for kind in AppKind} else named
        kind = AppKind.LUA if runtime is not None else AppKind(named)
        if runtime is not None and "cpp" in known:
            raise InvalidManifestError(f'The file `{origin}` has a "cpp" section, which only C++ apps have. Set "kind" to "cpp", or remove the section.', origin=origin)
        if kind is AppKind.CPP and "cpp" not in known:
            raise InvalidManifestError(f'The file `{origin}` describes a C++ app, so it names its sources in the "cpp" section.', origin=origin)
        if kind is AppKind.LUA and "cpp" in known:
            raise InvalidManifestError(f'The file `{origin}` has a "cpp" section, which only C++ apps have. Set "kind" to "cpp", or remove the section.', origin=origin)

        logo = known.get("splash", {}).get("logo")
        if logo and not (folder / "content" / logo).is_file():
            raise InvalidManifestError(
                f'The "splash.logo" of `{origin}` names `{Repository.shown(folder / "content" / logo)}`, which does not exist. Give it the path of an image relative to "content".',
                origin=origin,
            )

        cpp = CppSources.parse(known["cpp"], folder, origin) if "cpp" in known else None
        warnings = []
        if kind is AppKind.CPP and not cpp.lua and (folder / "source").exists():
            warnings.append(f'The C++ app `{origin}` runs no Lua, so the Lua files of `{Repository.shown(folder / "source")}` do not run. Set "cpp.lua" to true in it to run them.')
        native = tuple(NativeLibrary.parse(name, entry, folder, "app", origin) for name, entry in known.get("native", {}).items())
        plugins = tuple(
            PluginReference.parse(identifier, entry, built.origin_of(identifier) if built is not None else PluginReference.APP_ORIGIN) for identifier, entry in document.get("plugins", {}).items()
        )
        return AppManifest(
            folder=folder.resolve(),
            document=Frozen.freeze(document),
            name=known.get("name") or AppManifest.DEFAULT_NAME,
            identifier=known.get("identifier") or AppIdentifier.generate(folder),
            identifier_generated="identifier" not in known,
            version=known.get("version", AppManifest.DEFAULT_VERSION),
            # A whole number may be written with a fraction of zero, such as `3.0`, and no build number of a platform holds one.
            build=int(known.get("build", 1)),
            category=AppCategory(known["category"]) if "category" in known else None,
            kind=kind,
            cpp=cpp,
            native=native,
            plugins=plugins,
            platforms=Frozen.freeze(document.get("platforms", {})),
            warnings=tuple(warnings),
            profile=built,
            runtime=runtime,
            values=values,
            readings=tuple(reading for reading in values.readings(written) if reading.path[0] != BuildProfile.SECTION),
        )

    @staticmethod
    def is_parameter(path: tuple[object, ...]) -> bool:
        """Whether a path of the document leads to the value of a parameter of a plugin, in the plugins of the app or of a build profile."""
        if path[0] == BuildProfile.SECTION:
            path = path[2:]
        return path[0] == "parameters" or (path[0] == "plugins" and len(path) > 3 and path[2] == "parameters")

    @staticmethod
    def may_wait(path: tuple[object, ...]) -> bool:
        """Whether a missing variable of a path stops only the build that reads it: the sections of `platforms`, the parameters of the plugins and the build profiles that a command did not name."""
        return path[0] in ("platforms", BuildProfile.SECTION) or AppManifest.is_parameter(path)

    def settled(self, plugins: Sequence[PluginReference], secrets: Mapping[str, frozenset[str]]) -> AppManifest:
        """Returns the app with the parameters and settings that the resolution read for its plugins, whose document leaves out the secret parameters of each plugin that `secrets` names, so the package of the app and every description of it hold none."""
        document = Frozen.thaw(self.document)
        for plugin in plugins:
            entry = document["plugins"][plugin.id]
            if "parameters" in entry:
                entry["parameters"] = {name: Frozen.thaw(value) for name, value in plugin.parameters.items() if name not in secrets.get(plugin.id, frozenset())}
            if "settings" in entry:
                entry["settings"] = Frozen.thaw(plugin.settings)
        return dataclasses.replace(self, document=Frozen.freeze(document), plugins=tuple(plugins))

    @property
    def company(self) -> str:
        """The person or company that publishes the app, which is the app itself until `haylen.json` names one."""
        return str(self.document.get("company", self.name))

    @property
    def copyright(self) -> str:
        return str(self.document.get("copyright", f"Copyright © {self.company}"))

    @property
    def runs_lua(self) -> bool:
        """Whether the app runs Lua and links the Lua layer: every Lua app, and a C++ app whose "cpp.lua" is true, while the app of a language runtime holds no Lua."""
        if self.runtime is not None:
            return False
        return self.kind is AppKind.LUA or self.cpp.lua

    @property
    def serves_debugger(self) -> bool:
        """Whether the development session of the app serves a debugger on the port of `--debugger-port`: the debugger of the Lua layer for an app that runs Lua, or the debugger of the language runtime of its kind."""
        return self.runs_lua or self.runtime is not None

    @property
    def kind_name(self) -> str:
        """The kind of the app as its `haylen.json` writes it: `lua`, `cpp` or the kind of a language runtime."""
        return self.runtime if self.runtime is not None else self.kind.value

    @property
    def path(self) -> Path:
        return self.folder / AppManifest.FILE

    def require_identifier(self, reason: str) -> str:
        """Returns the identifier that `haylen.json` names, or fails for a step that a generated identifier cannot serve with the reason of the step."""
        if not self.identifier_generated:
            return self.identifier
        raise InvalidManifestError(
            f'{reason}, and `{self.origin}` names no "identifier". Add "identifier" to it with a reverse domain identifier of yours, such as "com.example.game".',
            origin=self.origin,
        )

    def package_manifest(self) -> Path:
        """Returns the `haylen.json` that the package of the app carries: the file of the app folder, or for an app without an identifier a copy in the build folder of the app with the generated identifier first, so every line keeps its number, or for a build profile a copy in the folder of the profile with the plugins of the profile and the identifier of the app, or for an app whose file reads environment variables a copy with their values, without the build profiles and what waits for a variable that this build does not read. The copy is written only when it changes, so its time tells the development server when the app changed it."""
        reads = EnvironmentValues.used(self.path.read_text(encoding="utf-8"))
        if self.profile is not None or reads:
            identity = {"identifier": self.identifier} if self.identifier_generated else {}
            folder = ProductFolders.app_folder(self.folder)
            copy = (folder if self.profile is None else folder / BuildProfile.SECTION / self.profile.name) / AppManifest.FILE
            document = {name: value for name, value in Frozen.thaw(self.document).items() if name != BuildProfile.SECTION}
            carried = EnvironmentValues.escaped(EnvironmentValues.without_pending(document)) if reads else document
            written = json.dumps({**identity, **carried}, indent=4, ensure_ascii=False) + "\n"
        elif not self.identifier_generated:
            return self.path
        else:
            text = self.path.read_text(encoding="utf-8")
            start = text.index("{") + 1
            entry = json.dumps({"identifier": self.identifier})[1:-1]
            separator = ", " if self.document else ""
            copy = ProductFolders.app_folder(self.folder) / AppManifest.FILE
            written = f"{text[:start]}{entry}{separator}{text[start:]}"
        Folders.write_changed(copy, written)
        return copy

    @property
    def origin(self) -> str:
        return Repository.shown(self.path)

    @property
    def app_groups(self) -> tuple[str, ...]:
        """The app groups of `storage.appGroups`, whose folders the app shares with other apps of its developer and with its extensions."""
        groups = self.section("storage").get("appGroups", ())
        return tuple(str(group) for group in groups) if isinstance(groups, Sequence) else ()

    def section(self, name: str) -> Mapping[str, object]:
        """Returns a section of the document, such as `window`, or an empty one."""
        value = self.document.get(name)
        return value if isinstance(value, Mapping) else Frozen.freeze({})
