import contextlib
import hashlib
import json
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.package_layout import PackageLayout
from haylen.model.product_folders import ProductFolders


class AppTextures:
    """Converts the OpenEXR images under `content` of an app and of every plugin of its package, wherever the plugin comes from, into the KTX2 textures of their light in the import cache of the app at the package paths of the images with the suffix `.ktx2`, `content/skies/studio.exr` into `content/skies/studio.ktx2`, with the content tool of the desktop SDK of this machine, since no device of an app reads OpenEXR. An image converts whenever it, its texture or the content tool differ from what the build folder of the app records for it, and the package of the app carries the texture and leaves the image out."""

    IMAGE = ".exr"
    TEXTURE = ".ktx2"
    # The record of the textures that the tooling converted, in the build folder of the app, with the digest of the inputs and of the texture of each image.
    RECORD = "haylen-textures.json"

    def __init__(self, context: ToolingContext, tool: ContentTool) -> None:
        self.context = context
        self.tool = tool

    @staticmethod
    def images(package: PackageLayout) -> list[tuple[str, Path]]:
        """Every OpenEXR image of the package by its name in the record."""
        images = []
        for prefix, folder in package.asset_folders:
            for path in sorted(folder.rglob(f"*{AppTextures.IMAGE}")) if folder.is_dir() else []:
                if path.is_file():
                    images.append((prefix + path.relative_to(folder).as_posix(), path))
        return images

    @staticmethod
    def source_digest(package: PackageLayout) -> str:
        """Hashes the name, the size and the time of the last change of every OpenEXR image of the package, which changes when an image is saved without reading images that may take hundreds of megabytes twice a second."""
        hashed = hashlib.sha256()
        for name, path in AppTextures.images(package):
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                hashed.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()

    @staticmethod
    def file_digest(path: Path) -> str | None:
        if not path.is_file():
            return None
        with path.open("rb") as file:
            return hashlib.file_digest(file, "sha256").hexdigest()

    def update(self, package: PackageLayout) -> list[Path]:
        """Converts the images of the package whose textures are out of date and returns the converted images. A texture is current when the build folder of the app records the digest of its image and of the content tool as they are now and the texture as it is now, so a texture that a person replaced converts again."""
        images = AppTextures.images(package)
        record_file = ProductFolders.app_folder(package.folder) / AppTextures.RECORD
        record = AppTextures.read_record(record_file)
        tool = AppTextures.file_digest(self.tool.executable) if images else None
        kept = {}
        converted = []
        for name, image in images:
            texture = AppTextures.output(package, image)
            texture.parent.mkdir(parents=True, exist_ok=True)
            inputs = hashlib.sha256(f"{tool}:{AppTextures.file_digest(image)}".encode()).hexdigest()
            entry = {"inputs": inputs, "texture": AppTextures.file_digest(texture)}
            if entry["texture"] is None or record.get(name) != entry:
                self.tool.texture(image, texture)
                entry["texture"] = AppTextures.file_digest(texture)
                converted.append(image)
                self.context.terminal.success(f"Converted `{Repository.shown(image)}` into `{Repository.shown(texture)}`.")
            kept[name] = entry
        if kept != record:
            record_file.parent.mkdir(parents=True, exist_ok=True)
            record_file.write_text(json.dumps(kept, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        AppTextures.remove_stale(package, {AppTextures.output(package, image) for _, image in images})
        return converted

    @staticmethod
    def output(package: PackageLayout, image: Path) -> Path:
        """The texture of an image in the import cache of the app, at the package path of the image with the suffix `.ktx2`."""
        return package.imported / Path(str(package.to_package(image))).with_suffix(AppTextures.TEXTURE)

    @staticmethod
    def remove_stale(package: PackageLayout, outputs: set[Path]) -> None:
        """Deletes the textures of the import cache whose images went away, so the package never carries a texture without its image."""
        for _, folder in package.asset_folders:
            converted = package.imported / str(package.to_package(folder))
            for path in converted.rglob(f"*{AppTextures.TEXTURE}") if converted.is_dir() else []:
                if path not in outputs:
                    path.unlink()

    @staticmethod
    def read_record(record_file: Path) -> dict[str, dict[str, str | None]]:
        """The record of the textures of the app, empty when the app converted none here yet or the record is damaged, so every image converts again."""
        try:
            record = json.loads(record_file.read_text(encoding="utf-8"))
        except FileNotFoundError, json.JSONDecodeError:
            return {}
        return record
