import re
from collections.abc import Iterator
from pathlib import Path

from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.model_formats import ModelFormats
from haylen.model.package_layout import PackageLayout


class Unused3D:
    """The 3D of Haylen that an app carries and never uses, which a build names with what it weighs. An app uses it once any of its files speaks of it: a module such as `haylen.graphics3d`, a header of `haylen/3d/`, a scene or a prefab of 3D or a model, in the app or in one of its plugins. A file that only mentions 3D counts too, so the note never asks an app to leave out what it needs."""

    # A color such as "#3D4F60" is no mention.
    MENTION = re.compile(rb"haylen[./]gltf|haylen/3d/|[a-z]3[dD]\b|[\"']3d[\"']")
    # The suffixes of the files whose text may use 3D: scripts, the data of scenes and the native code of every platform.
    TEXT = frozenset({".lua", ".json", ".cs", ".c", ".cc", ".cpp", ".h", ".hpp", ".m", ".mm", ".swift", ".kt", ".java", ".js", ".mjs"})
    # The code and data that the plugins of 3D add to a Release app of Android, which the download compresses, as `docs/tools/distribution.md` measures.
    PROGRAM_SIZE = 23_500_000
    DOWNLOAD_SIZE = 9_200_000

    @staticmethod
    def notes(app: AppManifest, layout: PackageLayout) -> list[str]:
        """The sentence for an app that keeps the 3D renderer and uses nothing of 3D, or none."""
        if BuiltInPlugins.RENDERER_3D in BuiltInPlugins.removed(app) or Unused3D.is_used(app, layout):
            return []
        removal = ", ".join(f'"{name}"' for name in BuiltInPlugins.ROOTS_3D)
        return [
            f'The app carries the 3D of Haylen and uses nothing of it. In a Release build for Android it takes about {Unused3D.PROGRAM_SIZE / 1_000_000:.1f} MB of the app and {Unused3D.DOWNLOAD_SIZE / 1_000_000:.1f} MB of its download, and every other platform carries it too. Leave it out with "engine": {{"remove": [{removal}]}} in `{app.origin}`.'
        ]

    @staticmethod
    def is_used(app: AppManifest, layout: PackageLayout) -> bool:
        return any(ModelFormats.is_imported(path.name) or ModelFormats.is_gltf(path.name) or Unused3D.mentions(path) for path in Unused3D.files(app, layout))

    @staticmethod
    def mentions(path: Path) -> bool:
        return path.suffix.lower() in Unused3D.TEXT and Unused3D.MENTION.search(path.read_bytes()) is not None

    @staticmethod
    def files(app: AppManifest, layout: PackageLayout) -> Iterator[Path]:
        """The files of the package besides `haylen.json`, whose sections of 3D use nothing by themselves, and the native code of the app and its plugins."""
        yield from (path for name, path in layout.sources().items() if name != PackageLayout.MANIFEST)
        folders = [*(app.folder / source for source in app.section("cpp").get("sources", ())), *layout.plugins.values()]
        for folder in folders:
            yield from (path for path in (folder.rglob("*") if folder.is_dir() else [folder]) if path.is_file())
