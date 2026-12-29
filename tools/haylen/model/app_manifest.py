import json
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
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

    @staticmethod
    def is_app(folder: Path) -> bool:
        return (folder / AppManifest.FILE).is_file()

    @staticmethod
    def write(folder: Path, document: Mapping[str, object]) -> None:
        """Writes the `haylen.json` of an app, the one writer of every command that edits it, with the indentation of the templates and the text of every language as it is."""
        (folder / AppManifest.FILE).write_text(json.dumps(document, indent=4, ensure_ascii=False) + "\n", encoding="utf-8")

    @staticmethod
    def load(folder: Path, profile: str | None = None) -> AppManifest:
        """Reads `haylen.json` of an app folder with the plugins of the build profile that `profile` names, or with the plugins of the app without one, and fails with every problem it has, each with its key."""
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

        SchemaValidator.of("haylen.schema.json").require(document, origin)
        AssetProfiles.check(document, origin)
        BuildProfile.check_all(document, origin)
        built = None
        if profile is not None:
            document, built = BuildProfile.apply(document, profile, origin)
        written = document.get("kind", AppKind.LUA.value)
        runtime = None if written in {kind.value for kind in AppKind} else written
        kind = AppKind.LUA if runtime is not None else AppKind(written)
        if runtime is not None and "cpp" in document:
            raise InvalidManifestError(f'The file `{origin}` has a "cpp" section, which only C++ apps have. Set "kind" to "cpp", or remove the section.', origin=origin)
        if kind is AppKind.CPP and "cpp" not in document:
            raise InvalidManifestError(f'The file `{origin}` describes a C++ app, so it names its sources in the "cpp" section.', origin=origin)
        if kind is AppKind.LUA and "cpp" in document:
            raise InvalidManifestError(f'The file `{origin}` has a "cpp" section, which only C++ apps have. Set "kind" to "cpp", or remove the section.', origin=origin)

        logo = document.get("splash", {}).get("logo")
        if logo and not (folder / "content" / logo).is_file():
            raise InvalidManifestError(
                f'The "splash.logo" of `{origin}` names `{Repository.shown(folder / "content" / logo)}`, which does not exist. Give it the path of an image relative to "content".',
                origin=origin,
            )

        cpp = CppSources.parse(document["cpp"], folder, origin) if "cpp" in document else None
        warnings = []
        if kind is AppKind.CPP and not cpp.lua and (folder / "source").exists():
            warnings.append(f'The C++ app `{origin}` runs no Lua, so the Lua files of `{Repository.shown(folder / "source")}` do not run. Set "cpp.lua" to true in it to run them.')
        native = tuple(NativeLibrary.parse(name, entry, folder, "app", origin) for name, entry in document.get("native", {}).items())
        plugins = tuple(
            PluginReference.parse(identifier, entry, built.origin_of(identifier) if built is not None else PluginReference.APP_ORIGIN) for identifier, entry in document.get("plugins", {}).items()
        )
        return AppManifest(
            folder=folder.resolve(),
            document=Frozen.freeze(document),
            name=document.get("name") or AppManifest.DEFAULT_NAME,
            identifier=document.get("identifier") or AppIdentifier.generate(folder),
            identifier_generated="identifier" not in document,
            version=document.get("version", AppManifest.DEFAULT_VERSION),
            # A whole number may be written with a fraction of zero, such as `3.0`, and no build number of a platform holds one.
            build=int(document.get("build", 1)),
            category=AppCategory(document["category"]) if "category" in document else None,
            kind=kind,
            cpp=cpp,
            native=native,
            plugins=plugins,
            platforms=Frozen.freeze(document.get("platforms", {})),
            warnings=tuple(warnings),
            profile=built,
            runtime=runtime,
        )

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
        """Returns the `haylen.json` that the package of the app carries: the file of the app folder, or for an app without an identifier a copy in the build folder of the app with the generated identifier first, so every line keeps its number, or for a build profile a copy in the folder of the profile with the plugins of the profile and the identifier of the app. The copy is written only when it changes, so its time tells the development server when the app changed it."""
        if self.profile is not None:
            identity = {"identifier": self.identifier} if self.identifier_generated else {}
            copy = ProductFolders.app_folder(self.folder) / BuildProfile.SECTION / self.profile.name / AppManifest.FILE
            written = json.dumps({**identity, **Frozen.thaw(self.document)}, indent=4, ensure_ascii=False) + "\n"
        elif not self.identifier_generated:
            return self.path
        else:
            text = self.path.read_text(encoding="utf-8")
            start = text.index("{") + 1
            entry = json.dumps({"identifier": self.identifier})[1:-1]
            separator = ", " if self.document else ""
            copy = ProductFolders.app_folder(self.folder) / AppManifest.FILE
            written = f"{text[:start]}{entry}{separator}{text[start:]}"
        if not copy.is_file() or copy.read_text(encoding="utf-8") != written:
            copy.parent.mkdir(parents=True, exist_ok=True)
            copy.write_text(written, encoding="utf-8")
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
