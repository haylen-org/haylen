import json
import re
import shutil
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.model.app_category import AppCategory
from haylen.model.app_dimension import AppDimension
from haylen.model.app_kind import AppKind
from haylen.model.app_manifest import AppManifest
from haylen.model.app_starter import AppStarter
from haylen.model.java_package import JavaPackage
from haylen.scaffold.plugin_scaffold import PluginScaffold


class AppScaffold:
    """Creates a new app from the layers of `templates`: `common` with `haylen.json`, the logo and the settings files of a repository, then `lua` or `cpp` with the code of its kind and the keys of `haylen.json` that its kind adds, in the fragment of its layer, and the local plugin `app` in `plugins/app` from the template of plugins, which holds the native code of the app on every platform. A starter other than the app itself, such as the lobby server, adds a layer with its code and brings no plugin. An app draws in 2D and leaves the plugins of 3D out through the `engine` section of the common layer, unless it starts in 3D, whose layer adds a first screen of 3D. The app holds no platform project, which every build generates from its backend."""

    COMMON = Repository.TEMPLATES / "common"
    KINDS: ClassVar[dict[AppKind, Path]] = {AppKind.LUA: Repository.TEMPLATES / "lua", AppKind.CPP: Repository.TEMPLATES / "cpp"}
    # The layers whose first screen draws in 3D, over the layer of their kind.
    KINDS_3D: ClassVar[dict[AppKind, Path]] = {AppKind.LUA: Repository.TEMPLATES / "lua-3d", AppKind.CPP: Repository.TEMPLATES / "cpp-3d"}
    KIND_WORDS: ClassVar[dict[AppKind, str]] = {AppKind.LUA: "Lua", AppKind.CPP: "C++"}
    # An identifier is also the application id of Android, whose parts start with a letter and hold letters, digits and underscores.
    IDENTIFIER = re.compile(r"[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)+")
    # The local plugin that holds the native code of the app.
    PLUGIN = "app"
    # The keys of `haylen.json` that a layer of a kind adds, which join the document of the common layer and never reach the app as a file.
    FRAGMENT = "haylen.fragment.json"
    IGNORED = frozenset({".DS_Store", FRAGMENT})

    @staticmethod
    def files(kind: AppKind, starter: AppStarter = AppStarter.APP, dimension: AppDimension = AppDimension.TWO) -> dict[str, Path]:
        """The files of the layers of a kind, a starter and a dimension by their path in the app, where a file of a later layer replaces one of the same path of the layers before it."""
        files: dict[str, Path] = {}
        layers = [AppScaffold.COMMON, AppScaffold.KINDS[kind]]
        if starter is not AppStarter.APP:
            layers.append(Repository.TEMPLATES / starter.value)
        elif dimension is AppDimension.THREE:
            layers.append(AppScaffold.KINDS_3D[kind])
        for layer in layers:
            for path in sorted(layer.rglob("*")):
                if path.is_file() and path.name not in AppScaffold.IGNORED:
                    files[path.relative_to(layer).as_posix()] = path
        return files

    @staticmethod
    def create(
        folder: Path,
        kind: AppKind,
        category: AppCategory | None,
        name: str | None,
        identifier: str | None,
        orientation: str,
        starter: AppStarter = AppStarter.APP,
        dimension: AppDimension = AppDimension.TWO,
    ) -> AppManifest:
        Folders.require_new(folder)
        if starter is not AppStarter.APP and kind is not AppKind.LUA:
            raise InvalidOptionError(f'The starter "{starter.value}" is a Lua app. Leave out "--kind", or create an app of your own with "--kind {kind.value}" and no "--starter".')
        slug = re.sub(r"[^a-z0-9]+", "-", folder.name.lower()).strip("-")
        title = name or " ".join(word.capitalize() for word in slug.split("-")) or AppManifest.DEFAULT_NAME
        if identifier is not None and not AppScaffold.IDENTIFIER.fullmatch(identifier):
            raise InvalidOptionError(
                f'The identifier "{identifier}" is not a reverse domain identifier such as "com.example.game", whose parts start with a letter and hold letters, digits and underscores.'
            )
        word = JavaPackage.reserved_word(identifier) if identifier is not None else None
        if word is not None:
            raise InvalidOptionError(f'The identifier "{identifier}" is also the Java package of the app on Android, and Java reserves the word "{word}". Name another identifier with "--identifier".')
        for relative, source in AppScaffold.files(kind, starter, dimension).items():
            target = folder / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
        # A starter other than the app itself holds no native code of its own.
        if starter is AppStarter.APP:
            # The Kotlin package of the plugin follows the identifier of the app, apart from the namespace of the app module, which the identifier takes, and without one it is the package that the id of the plugin gives.
            package = f"{identifier}.{AppScaffold.PLUGIN}" if identifier is not None else None
            PluginScaffold.create(folder / "plugins" / AppScaffold.PLUGIN, AppScaffold.PLUGIN, package)

        manifest_path = folder / AppManifest.FILE
        document = json.loads(manifest_path.read_text(encoding="utf-8"))
        document.update({"name": title, "orientation": orientation})
        # The identifier follows the name and the category follows the build number, where the template keeps the identity of the app.
        if identifier is not None:
            document = AppScaffold.insert(document, "name", "identifier", identifier)
        if category is not None:
            document = AppScaffold.insert(document, "build", "category", category.value)
        document["window"]["title"] = title
        # The common layer leaves 3D out of an app, which an app of 3D keeps.
        if dimension is AppDimension.THREE:
            del document["engine"]
        if starter is not AppStarter.APP:
            document["plugins"] = {}
        document = AppScaffold.join(document, AppScaffold.KINDS[kind] / AppScaffold.FRAGMENT)
        # The starter app is laid out for landscape, so a portrait app turns its window and design resolution upright.
        if orientation == "portrait":
            for section in (document["window"], document["design"]):
                section["width"], section["height"] = section["height"], section["width"]
        AppManifest.write(folder, document)
        return AppManifest.load(folder)

    @staticmethod
    def join(document: dict, fragment: Path) -> dict:
        """The document with the keys of the fragment of a kind before `plugins`, the section that closes the manifest of every app, or the document as it is for a kind whose layer has no fragment."""
        if not fragment.is_file():
            return document
        keys = json.loads(fragment.read_text(encoding="utf-8"))
        return {**{key: value for key, value in document.items() if key != "plugins"}, **keys, "plugins": document["plugins"]}

    @staticmethod
    def insert(document: dict, after: str, key: str, value: object) -> dict:
        entries = list(document.items())
        place = [name for name, _ in entries].index(after) + 1
        return dict([*entries[:place], (key, value), *entries[place:]])
