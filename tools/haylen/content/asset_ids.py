import contextlib
import hashlib
import json
import re
from pathlib import Path, PurePosixPath

from haylen.content.app_textures import AppTextures
from haylen.core.errors.invalid_asset_id_error import InvalidAssetIdError
from haylen.core.repository import Repository
from haylen.model.package_layout import PackageLayout


class AssetIds:
    """Joins the ids of the assets of an app and of every plugin of its package, wherever the plugin comes from, into the index `haylen-asset-ids.json` in the import cache of the app, which the package carries and through which the engine finds the asset of a reference `id:<id>`. A file beside an asset with the name of the asset and the suffix `.id`, such as `content/images/hero.png.id`, holds its id, and the package leaves those files out. An id names the file that the package carries, so the id of an OpenEXR image names its KTX2 texture, while a file that a tool extension converts takes no id, since the package carries what the extension writes in its place."""

    # An id is 1 to 128 letters, digits, dots, dashes and underscores that starts with a letter or a digit, as the engine reads it.
    PATTERN = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}")

    @staticmethod
    def files(package: PackageLayout) -> list[tuple[str, Path]]:
        """Every file of an id of the package with the asset path of its asset, in the order of the paths."""
        found = []
        for prefix, folder in package.asset_folders:
            for path in sorted(folder.rglob(f"*{PackageLayout.ID_SUFFIX}")) if folder.is_dir() else []:
                if path.is_file():
                    found.append((prefix + path.relative_to(folder).as_posix().removesuffix(PackageLayout.ID_SUFFIX), path))
        return found

    @staticmethod
    def source_digest(package: PackageLayout) -> str:
        """Hashes the name, the size and the time of the last change of every file of an id, which changes when one is saved, moves with its asset or goes away."""
        hashed = hashlib.sha256()
        for name, path in AssetIds.files(package):
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                hashed.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()

    @staticmethod
    def collect(package: PackageLayout) -> dict[str, str]:
        """Reads the asset path of every asset of the package that has an id, by its id, and stops at an id that breaks the rule, a file of an id without its asset or for a file that a tool extension converts and two assets with one id, naming the files."""
        ids: dict[str, str] = {}
        owners: dict[str, Path] = {}
        for asset, path in AssetIds.files(package):
            identifier = path.read_text(encoding="utf-8").strip()
            shown = Repository.shown(path)
            if not AssetIds.PATTERN.fullmatch(identifier):
                raise InvalidAssetIdError(
                    f'The file `{shown}` holds "{identifier}", which is no id of an asset. Write 1 to 128 letters, digits, dots, dashes and underscores that start with a letter or a digit.'
                )
            if not path.with_suffix("").is_file():
                raise InvalidAssetIdError(f"The file `{shown}` gives an id to `{Repository.shown(path.with_suffix(''))}`, which does not exist. Move the file of the id with its asset, or delete it.")
            if any(asset.endswith(suffix) for suffix in package.converted):
                raise InvalidAssetIdError(
                    f"The file `{shown}` gives an id to a file that a tool extension converts, which the package does not carry. Give the id to the asset that the app loads, or delete the file of the id."
                )
            if identifier in ids:
                raise InvalidAssetIdError(f'The files `{Repository.shown(owners[identifier])}` and `{shown}` give two assets the id "{identifier}". Give each asset an id of its own.')
            ids[identifier] = str(PurePosixPath(asset).with_suffix(AppTextures.TEXTURE)) if PurePosixPath(asset).suffix in PackageLayout.CONVERTED else asset
            owners[identifier] = path
        return dict(sorted(ids.items()))

    @staticmethod
    def update(package: PackageLayout) -> bool:
        """Writes the index of the ids of the package into the import cache of the app, or removes it for a package without ids, and returns whether the index changed. An index that holds the same ids stays as it is, so the development server sends it only when an id changed."""
        ids = AssetIds.collect(package)
        index = package.imported / PackageLayout.ASSET_IDS
        if not ids:
            existed = index.is_file()
            index.unlink(missing_ok=True)
            return existed
        text = json.dumps({"ids": ids}, indent=2, sort_keys=True) + "\n"
        if index.is_file() and index.read_text(encoding="utf-8") == text:
            return False
        index.parent.mkdir(parents=True, exist_ok=True)
        index.write_text(text, encoding="utf-8")
        return True
