import contextlib
import dataclasses
import shutil
import zipfile
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path
from types import MappingProxyType

from haylen.model.app_manifest import AppManifest
from haylen.model.product_folders import ProductFolders


@dataclass(frozen=True)
class PackageLayout:
    """Where the files of the package of an app lie on disk. The package holds `haylen.json` and `content` of the app folder and `plugins/<id>/plugin.json` and `plugins/<id>/content` of every plugin, wherever the plugin folder is, so the runtime never resolves a reference, but no OpenEXR image, whose KTX2 texture the import cache of the app holds, with the shader packages that the tooling compiles from `content/shaders` and the index of the ids of the assets that it joins from the files `<asset>.id`, and no such file, and no file that an importer or a compiler of a tool extension converts, whose results under `processed` the package carries in its place, the package of an app that runs Lua also holds `source` of the app and `plugins/<id>/source` of every plugin, the package of an app of the kind of a language runtime holds the folder of its sources that the runtime names, and the package of a built product holds `haylen-shaders` with the shader packages of 3D that the content tool wrote into the folder of the product for the features of 3D of the app. The package of a variant of the app, such as an App Clip, keeps only the assets that the variant names, besides every file outside the content."""

    MANIFEST = "haylen.json"
    CONTENT = "content"
    SOURCE = "source"
    SHADERS = "haylen-shaders"
    PLUGIN_MANIFEST = "plugin.json"
    IGNORED = frozenset({".DS_Store"})
    # The suffixes of the images that the build of an app converts into the textures beside them, which the package carries instead, since no device reads them.
    CONVERTED = frozenset({".exr"})
    # The suffix of the files beside assets that hold their ids, which the tooling joins into the index `ASSET_IDS` that the package carries instead.
    ID_SUFFIX = ".id"
    ASSET_IDS = "haylen-asset-ids.json"

    folder: Path
    plugins: Mapping[str, Path]
    lua: bool
    manifest: Path
    shaders: Path | None = None
    processed: Path | None = None
    converted: frozenset[str] = frozenset()
    # The build profile whose plugins the package carries, which the development server reads the layout with again.
    profile: str | None = None
    # The folders of the app that hold the sources of its language runtime, such as `scripts`.
    languages: tuple[str, ...] = ()
    # The asset paths of the files and folders that the package of a variant of the app keeps, or none for the package of the app, which keeps every asset.
    kept: tuple[str, ...] | None = None

    @staticmethod
    def of(folder: Path, plugins: Mapping[str, Path], lua: bool) -> PackageLayout:
        return PackageLayout(folder, MappingProxyType(dict(plugins)), lua, folder / PackageLayout.MANIFEST)

    @staticmethod
    def of_app(
        app: AppManifest, plugins: Mapping[str, Path], shaders: Path | None = None, processed: Path | None = None, converted: frozenset[str] = frozenset(), languages: tuple[str, ...] = ()
    ) -> PackageLayout:
        """The layout of the package of an app, whose `haylen.json` carries the identity that the tooling resolved for it, with the folder that holds the shader packages of 3D of a built product, the folder of the files that tool extensions wrote for it with the suffixes of the files that they convert and the folders of the sources of its language runtime."""
        profile = app.profile.name if app.profile is not None else None
        return PackageLayout(app.folder, MappingProxyType(dict(plugins)), app.runs_lua, app.package_manifest(), shaders, processed, converted, profile, languages)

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
        if self.lua:
            roots.append((PackageLayout.SOURCE, self.folder / PackageLayout.SOURCE))
        roots += [(language, self.folder / language) for language in self.languages]
        for identifier, plugin in self.plugins.items():
            roots.append((f"plugins/{identifier}/{PackageLayout.PLUGIN_MANIFEST}", plugin / PackageLayout.PLUGIN_MANIFEST))
            roots.append((f"plugins/{identifier}/{PackageLayout.CONTENT}", plugin / PackageLayout.CONTENT))
            if self.lua:
                roots.append((f"plugins/{identifier}/{PackageLayout.SOURCE}", plugin / PackageLayout.SOURCE))
        return roots

    @property
    def imported(self) -> Path:
        """The import cache of the app, whose compiled shaders and converted textures the package carries by their package paths."""
        return ProductFolders.imported(self.folder)

    def sources(self) -> dict[str, Path]:
        """Every file of the app and its plugins that the package takes or that a tool extension converts, by its package path, in the order of the paths."""
        found: dict[str, Path] = {}
        for prefix, root in self.roots:
            if root.is_file():
                found[prefix] = root
                continue
            for path in root.rglob("*") if root.is_dir() else []:
                if path.is_file() and path.name not in PackageLayout.IGNORED and path.suffix not in PackageLayout.CONVERTED and path.suffix != PackageLayout.ID_SUFFIX:
                    found[f"{prefix}/{path.relative_to(root).as_posix()}"] = path
        return dict(sorted(found.items()))

    def files(self) -> dict[str, Path]:
        """Every file of the package by its package path, in the order of the paths, which a variant leaves out of the assets it does not keep: the sources without the files that the importers and compilers of tool extensions convert, whose suffixes `converted` names, with the files of the import cache of the app and with the files that tool extensions wrote under `processed` in place of the sources of their paths."""
        found = {relative: path for relative, path in self.sources().items() if not any(relative.endswith(suffix) for suffix in self.converted)}
        for path in self.imported.rglob("*") if self.imported.is_dir() else []:
            if path.is_file():
                found[path.relative_to(self.imported).as_posix()] = path
        if self.processed is not None and self.processed.is_dir():
            for path in self.processed.rglob("*"):
                if path.is_file():
                    found[path.relative_to(self.processed).as_posix()] = path
        return {relative: path for relative, path in sorted(found.items()) if self.keeps(relative)}

    def to_disk(self, path: str) -> Path:
        """Returns where a package path lies on disk: the file that a tool extension wrote for it, the file of the import cache, or else the file of the app or a plugin. A path outside the plugins names a file of the app folder."""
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
        if self.processed is not None:
            with contextlib.suppress(ValueError):
                return resolved.relative_to(self.processed.resolve()).as_posix()
        with contextlib.suppress(ValueError):
            return resolved.relative_to(self.imported.resolve()).as_posix()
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

        for path in sorted(staged.rglob("*"), reverse=True):
            if path.is_dir() and not any(path.iterdir()):
                path.rmdir()
            elif not path.is_dir() and path.relative_to(staged).as_posix() not in files:
                path.unlink()
        return staged

    def zip(self, output: Path) -> None:
        output.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
            for relative, path in self.files().items():
                archive.write(path, relative)
