import contextlib
import dataclasses
import shutil
import zipfile
from collections.abc import Iterable, Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path
from types import MappingProxyType

from haylen.core.file_suffix import FileSuffix
from haylen.core.folders import Folders
from haylen.model.app_manifest import AppManifest
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.model_formats import ModelFormats
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.prepared_record import PreparedRecord
from haylen.model.product_folders import ProductFolders


@dataclass(frozen=True)
class PackageLayout:
    """Where the files of the package of an app lie on disk. The package holds `haylen.json` and `content` of the app folder and `plugins/<id>/plugin.json` and `plugins/<id>/content` of every plugin, wherever the plugin folder is, so the runtime never resolves a reference, with the assets that the model tool prepared for the platform of the package in place of their sources, the shader packages that the tooling compiles from `content/shaders`, the GLB files that Blender converts the models of other formats into and the index of the ids of the assets that it joins from the files `<asset>.id`, but no such file, no OpenEXR image, whose KTX2 texture it carries, no model that converts and no file that an importer or a compiler of a tool extension converts, whose results under `processed` the package carries in its place, the package of an app that runs Lua also holds `source` of the app and `plugins/<id>/source` of every plugin, the package of an app of the kind of a language runtime holds `source` of the app, where the runtime names the folder of its sources, and the package of a built product holds `haylen-shaders` with the shader packages of 3D that the content tool wrote into the folder of the product for the features of 3D of the app. The package of a variant of the app, such as an App Clip, keeps only the assets that the variant names, besides every file outside the content."""

    MANIFEST = "haylen.json"
    CONTENT = "content"
    SOURCE = "source"
    SHADERS = "haylen-shaders"
    PLUGIN_MANIFEST = "plugin.json"
    IGNORED = frozenset({".DS_Store"})
    # The suffixes of the images that the build of an app converts into the textures beside them, which the package carries instead, since no device reads them.
    CONVERTED = frozenset({".exr"})
    # The suffix of the material graphs, which the package carries compiled when the tooling made them from the materials of a model.
    GRAPH = ".materialgraph"
    # The suffix of the files beside assets that hold their ids, which the tooling joins into the index `ASSET_IDS` that the package carries instead.
    ID_SUFFIX = ".id"
    ASSET_IDS = "haylen-asset-ids.json"

    folder: Path
    plugins: Mapping[str, Path]
    lua: bool
    manifest: Path
    # The `plugin.json` that the package carries for each plugin that gives another file than the one of its folder, such as the copy with the values of the environment variables that it reads.
    plugin_manifests: Mapping[str, Path] = MappingProxyType({})
    shaders: Path | None = None
    processed: Path | None = None
    converted: frozenset[str] = frozenset()
    # The build profile whose plugins the package carries, which the development server reads the layout with again.
    profile: str | None = None
    # The kind of the language runtime of the app, whose sources lie in `source` of the app, such as `csharp`.
    runtime: str | None = None
    # The asset paths of the files and folders that the package of a variant of the app keeps, or none for the package of the app, which keeps every asset.
    kept: tuple[str, ...] | None = None
    # The suffixes of the asset files that plugins of the app load at run time, which reach the package as they are.
    loaded: frozenset[str] = frozenset()
    # The section `models` of `haylen.json`, whose profiles may keep a model of another format as it is.
    models: Mapping[str, object] = MappingProxyType({})
    # The platform whose assets the package carries, whose texture formats the profiles of `textures` name, or none for a package without a target.
    platform: str | None = None
    # The folder of the shader packages with the Metal libraries of the kind of device of an Apple product, which the package carries in place of those of the import cache, or none for every other package.
    device_shaders: Path | None = None

    @staticmethod
    def of(folder: Path, plugins: Mapping[str, Path], lua: bool) -> PackageLayout:
        return PackageLayout(folder, MappingProxyType(dict(plugins)), lua, folder / PackageLayout.MANIFEST)

    @staticmethod
    def of_app(
        app: AppManifest,
        plugins: Mapping[str, Path],
        plugin_manifests: Mapping[str, Path] = MappingProxyType({}),
        shaders: Path | None = None,
        processed: Path | None = None,
        converted: frozenset[str] = frozenset(),
        runtime: str | None = None,
        platform: str | None = None,
        loaded: frozenset[str] = frozenset(),
    ) -> PackageLayout:
        """The layout of the package of an app, whose `haylen.json` carries the identity that the tooling resolved for it, with the folder that holds the shader packages of 3D of a built product, the folder of the files that tool extensions wrote for it with the suffixes of the files that they convert, the kind of its language runtime, the platform that its assets are prepared for and the suffixes of the files that its plugins load at run time."""
        profile = app.profile.name if app.profile is not None else None
        return PackageLayout(
            folder=app.folder,
            plugins=MappingProxyType(dict(plugins)),
            lua=app.runs_lua,
            manifest=app.package_manifest(),
            plugin_manifests=MappingProxyType(dict(plugin_manifests)),
            shaders=shaders,
            processed=processed,
            converted=converted,
            profile=profile,
            runtime=runtime,
            loaded=loaded,
            models=app.section("models"),
            platform=platform,
        )

    @staticmethod
    def plugin_files(app: AppManifest, plugins: Iterable[PluginManifest]) -> tuple[dict[str, Path], dict[str, Path]]:
        """The folder of each plugin and the `plugin.json` that the package of the app carries for it."""
        manifests = tuple(plugins)
        return {plugin.id: plugin.folder for plugin in manifests}, {plugin.id: plugin.package_manifest(app.folder) for plugin in manifests}

    def variant(self, app: AppManifest, kept: Sequence[str]) -> PackageLayout:
        """The layout of the package of a variant of the app, which keeps the assets that `kept` names, each a file or a folder, and those that the engine reads before any Lua runs: the splash logo and the folder of the languages of the section `localization`."""
        started = [str(value) for value in (app.section("splash").get("logo"), app.section("localization").get("folder")) if value]
        return dataclasses.replace(self, kept=tuple(dict.fromkeys([*kept, *started])))

    @staticmethod
    def asset_path(relative: str) -> str | None:
        """The asset path of a file of the content of the app or a plugin by its package path, or nothing for a file outside the content."""
        prefix = f"{PackageLayout.CONTENT}/"
        if relative.startswith(prefix):
            return relative[len(prefix) :]
        parts = relative.split("/", 3)
        if len(parts) == 4 and parts[0] == "plugins" and parts[2] == PackageLayout.CONTENT:
            return f"@{parts[1]}/{parts[3]}"
        return None

    @staticmethod
    def package_path(asset: str) -> str:
        """The package path of a file of the content by its asset path, the inverse of `asset_path`."""
        if asset.startswith("@"):
            plugin, relative = asset[1:].split("/", 1)
            return f"plugins/{plugin}/{PackageLayout.CONTENT}/{relative}"
        return f"{PackageLayout.CONTENT}/{asset}"

    def keeps(self, relative: str) -> bool:
        """Whether the package holds a file by its package path: every file of the package of the app, and in the package of a variant every file outside the content and the assets inside what the variant keeps."""
        asset = PackageLayout.asset_path(relative)
        if self.kept is None or asset is None:
            return True
        return any(asset == path or asset.startswith(f"{path}/") for path in self.kept)

    @property
    def asset_folders(self) -> list[tuple[str, Path]]:
        """The content folders of the package, each with the prefix that the asset paths give its files: none for the app and `@<id>/` for a plugin."""
        folders = [("", self.folder / PackageLayout.CONTENT)]
        folders.extend((f"@{identifier}/", plugin / PackageLayout.CONTENT) for identifier, plugin in self.plugins.items())
        return folders

    @property
    def roots(self) -> list[tuple[str, Path]]:
        """The package path of every file and folder of the package with where it lies on disk."""
        roots = [(PackageLayout.MANIFEST, self.manifest), (PackageLayout.CONTENT, self.folder / PackageLayout.CONTENT)]
        if self.shaders is not None:
            roots.append((PackageLayout.SHADERS, self.shaders / PackageLayout.SHADERS))
        if self.lua or self.runtime is not None:
            roots.append((PackageLayout.SOURCE, self.folder / PackageLayout.SOURCE))
        for identifier, plugin in self.plugins.items():
            roots.append((f"plugins/{identifier}/{PackageLayout.PLUGIN_MANIFEST}", self.plugin_manifests.get(identifier, plugin / PackageLayout.PLUGIN_MANIFEST)))
            roots.append((f"plugins/{identifier}/{PackageLayout.CONTENT}", plugin / PackageLayout.CONTENT))
            if self.lua:
                roots.append((f"plugins/{identifier}/{PackageLayout.SOURCE}", plugin / PackageLayout.SOURCE))
        return roots

    @property
    def imported(self) -> Path:
        """The import cache of the app, whose compiled shaders the package carries by their package paths."""
        return ProductFolders.imported(self.folder)

    @property
    def prepared(self) -> Path:
        """The assets that the model tool prepared for the platform of the package, which the package carries in place of the files at their package paths."""
        return ProductFolders.prepared(self.folder, self.platform)

    def sources(self) -> dict[str, Path]:
        """Every file of the app and its plugins that the package takes or that a tool extension or the model tool converts, by its package path, in the order of the paths."""
        found: dict[str, Path] = {}
        for prefix, root in self.roots:
            if root.is_file():
                found[prefix] = root
                continue
            for path in root.rglob("*") if root.is_dir() else []:
                if path.is_file() and path.name not in PackageLayout.IGNORED and path.suffix != PackageLayout.ID_SUFFIX:
                    found[f"{prefix}/{path.relative_to(root).as_posix()}"] = path
        return dict(sorted(found.items()))

    def converts(self, path: str) -> bool:
        """Whether Blender may convert a file by its package path: a model of the content of a format that Blender imports or a glTF file, unless a tool extension takes its suffix, a plugin loads it at run time or its profile of `models` keeps it as it is."""
        asset = PackageLayout.asset_path(path)
        if asset is None or not (ModelFormats.is_imported(path) or ModelFormats.is_gltf(path)):
            return False
        if FileSuffix.ends_with(path, self.converted) or FileSuffix.of(path) in self.loaded:
            return False
        profile = AssetProfiles.of_asset(self.models, asset)
        return profile is None or bool(profile.get("convert", True))

    def conversions(self) -> dict[str, Mapping[str, object]]:
        """The entries of the record of the models that Blender converted for this package, by the package paths of the models, without those that another build profile of the app converts and those whose files went away."""
        record = PreparedRecord.read(PreparedRecord.file(self.imported))
        return {path: entry for path, entry in record.items() if self.converts(path) and self.source(path) is not None}

    def source(self, path: str) -> Path | None:
        """The file of the app or of a plugin of the package at a package path, or none where they hold no file."""
        for prefix, root in self.roots:
            if path == prefix or path.startswith(f"{prefix}/"):
                file = root / path[len(prefix) + 1 :] if path != prefix else root
                return file if file.is_file() else None
        return None

    def unprepared(self) -> dict[str, Path]:
        """Every file of the package by its package path before the model tool prepares its assets, in the order of the paths, with the OpenEXR images: the sources without the files that the importers and compilers of tool extensions convert, whose suffixes `converted` names, and without the models of other formats than glTF, with the files of the import cache of the app, such as the GLB files of those models, and with the files that tool extensions wrote under `processed` in place of the sources of their paths."""
        conversions = self.conversions()
        replaced = {path for entry in conversions.values() for path in entry["replaces"]}
        found = {}
        for relative, path in self.sources().items():
            if FileSuffix.ends_with(relative, self.converted) or relative in replaced or (ModelFormats.is_imported(relative) and self.converts(relative)):
                continue
            found[relative] = path

        # The import cache serves every build profile of the app, so it may hold the models and the plugins that another profile brings.
        models = {output for entry in conversions.values() for output in entry["outputs"]}
        for relative, path in PackageLayout.files_under(self.imported).items():
            if self.lists(relative) and (relative in models or path.suffix != ModelFormats.GLB):
                found[relative] = path
        if self.processed is not None:
            found |= PackageLayout.files_under(self.processed)
        return dict(sorted(found.items()))

    def lists(self, path: str) -> bool:
        """Whether a package path lies in the app or in a plugin of the package."""
        parts = path.split("/", 2)
        return parts[0] != "plugins" or (len(parts) == 3 and parts[1] in self.plugins)

    def files(self) -> dict[str, Path]:
        """Every file of the package by its package path, in the order of the paths, which a variant leaves out of the assets it does not keep: the files with the prepared assets of the platform in place of their sources and without the files that these replace, such as the buffer that a prepared `.gltf` file no longer reads, and the shader packages of an Apple product with their Metal libraries. A variant that keeps an asset also keeps every file that the preparation of the asset wrote."""
        record = PreparedRecord.read(PreparedRecord.file(self.prepared))
        replaced = {path for entry in record.values() for path in entry["replaces"]}
        found = {relative: path for relative, path in self.unprepared().items() if FileSuffix.of(path) not in PackageLayout.CONVERTED and relative not in replaced}
        found |= {relative: path for relative, path in PackageLayout.files_under(self.prepared).items() if FileSuffix.of(path) != PackageLayout.GRAPH}
        if self.device_shaders is not None:
            found |= PackageLayout.files_under(self.device_shaders)
        kept = {output for asset, entry in record.items() if self.keeps(asset) for output in entry["outputs"]}
        return {relative: path for relative, path in sorted(found.items()) if relative in kept or self.keeps(relative)}

    @staticmethod
    def files_under(folder: Path) -> dict[str, Path]:
        """Every file under a folder that holds files of the package by their package paths, or none for a folder that no step wrote yet."""
        return {path.relative_to(folder).as_posix(): path for path in folder.rglob("*") if path.is_file()} if folder.is_dir() else {}

    def to_disk(self, path: str) -> Path:
        """Returns where a package path lies on disk: the asset that the model tool prepared for it, the file that a tool extension wrote for it, the file of the import cache, or else the file of the app or a plugin. A path outside the plugins names a file of the app folder."""
        if (self.prepared / path).is_file():
            return self.prepared / path
        if self.processed is not None and (self.processed / path).is_file():
            return self.processed / path
        if (self.imported / path).is_file():
            return self.imported / path
        for prefix, root in self.roots:
            if path == prefix:
                return root
            if path.startswith(f"{prefix}/"):
                return root / path[len(prefix) + 1 :]
        return self.folder / path

    def to_package(self, file: Path) -> str | None:
        """Returns the package path of a file on disk, or nothing for a file outside the package. The plugins come first, since a plugin folder may lie inside the app folder."""
        resolved = file.resolve()
        for written in (self.prepared, self.processed, self.imported):
            if written is not None and resolved.is_relative_to(written.resolve()):
                return resolved.relative_to(written.resolve()).as_posix()
        for prefix, root in sorted(self.roots, key=lambda entry: len(entry[1].resolve().parts), reverse=True):
            with contextlib.suppress(ValueError):
                relative = resolved.relative_to(root.resolve()).as_posix()
                return prefix if relative == "." else f"{prefix}/{relative}"
        return None

    def stage(self, staged: Path) -> Path:
        """Brings a copy of the package up to date, copying the files that changed and deleting the ones that left, and returns it. Players and the content tool read a package folder, which holds every plugin at `plugins/<id>/` only in such a copy."""
        files = self.files()
        for relative, path in files.items():
            target = staged / relative
            status = path.stat()
            if target.is_file() and target.stat().st_size == status.st_size and target.stat().st_mtime_ns == status.st_mtime_ns:
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)

        Folders.keep_only(staged, files)
        return staged

    def zip(self, output: Path) -> None:
        output.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
            for relative, path in self.files().items():
                archive.write(path, relative)
