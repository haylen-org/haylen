import functools
from collections.abc import Mapping
from pathlib import Path, PurePosixPath

from haylen.content.app_models import AppModels
from haylen.content.asset_task import AssetTask
from haylen.content.gltf_references import GltfReferences
from haylen.content.model_tool import ModelTool
from haylen.core.file_suffix import FileSuffix
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.model_formats import ModelFormats
from haylen.model.package_layout import PackageLayout


class AppTextures:
    """The images of the content of an app and of its plugins that the model tool encodes into KTX2 textures. An image takes the texture profile of the first rule of `textures.rules` of `haylen.json` that matches its asset path, in the formats that the profile lists for the platform of the package, and its texture keeps the package path of the image, since the engine tells a texture by its first bytes, so the app loads it by the same name on every platform. An OpenEXR image, which no device reads, always converts, without a profile into the half floats of its light with their mip levels, and its texture takes the suffix `.ktx2`. The logo of the splash screen stays an image, since the platforms show it before the engine starts."""

    OPENEXR = ".exr"
    IMAGES = frozenset({OPENEXR, ".png", ".jpg", ".jpeg", ".webp", ".hdr", ".tga", ".bmp", ".gif"})
    TEXTURE = ".ktx2"
    # What an OpenEXR image that no profile names becomes.
    OPENEXR_FORMATS = ("none",)
    OPENEXR_PROFILE: Mapping[str, object] = {"mipmaps": True}

    # Why an image of a model stays as it is.
    LIGHT = "it holds the light of a model, whose dark parts would show the blocks of a compressed texture"
    PIXELS = "a model reads its pixels for a layer of a material, a video or a procedural texture"

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    @staticmethod
    def takes(path: str) -> bool:
        """Whether a file is an image that a rule may name, by its package path."""
        return PackageLayout.asset_path(path) is not None and FileSuffix.of(path) in AppTextures.IMAGES

    @staticmethod
    def output(path: str) -> str:
        """The path of the texture of an image, which is the path of the image besides the suffix of an OpenEXR image."""
        image = PurePosixPath(path)
        return image.with_suffix(AppTextures.TEXTURE).as_posix() if FileSuffix.of(path) == AppTextures.OPENEXR else path

    def tasks(self, app: AppManifest, layout: PackageLayout) -> list[AssetTask]:
        """The images of the package that the model tool encodes for its platform."""
        section = app.section("textures")
        logo = app.section("splash").get("logo")
        files = layout.unprepared()
        kept = AppTextures.kept(files) if section.get("rules") else {}
        tasks = []
        for path, source in files.items():
            asset = PackageLayout.asset_path(path)
            if asset is None or asset == logo or not AppTextures.takes(path):
                continue
            profile = AssetProfiles.of_asset(section, asset)
            if profile is not None and path in kept:
                tasks.append(AssetTask(path, source, path, {"kept": kept[path]}, functools.partial(self.keep, source, kept[path])))
            elif profile is not None:
                tasks.append(self.task(path, source, AssetProfiles.formats(profile, layout.platform), profile))
            elif FileSuffix.of(path) == AppTextures.OPENEXR:
                tasks.append(self.task(path, source, AppTextures.OPENEXR_FORMATS, AppTextures.OPENEXR_PROFILE))
        return tasks

    @staticmethod
    def kept(files: Mapping[str, Path]) -> dict[str, str]:
        """The images of the models beside them that stay as they are, each with the reason: those that hold light, whose dark parts would show the blocks of a compressed texture, and those whose pixels the engine reads, which only the GPU reads in a compressed texture."""
        found = {}
        for path, file in files.items():
            if ModelFormats.is_gltf(path) and AppModels.takes(path):
                document = GltfReferences.read(file)
                found |= dict.fromkeys(GltfReferences.pixels(document, path), AppTextures.PIXELS)
                found |= dict.fromkeys(GltfReferences.lights(document, path), AppTextures.LIGHT)
        return found

    def keep(self, source: Path, reason: str, output: Path) -> None:
        """Writes no texture, so the package takes the image itself, and says why the rule does not apply."""
        self.tool.context.terminal.note(f'Kept `{Repository.shown(source)}` as it is, although a rule of "textures" names it, since {reason}.')

    def task(self, path: str, source: Path, formats: tuple[str, ...], profile: Mapping[str, object]) -> AssetTask:
        options = {**profile, "formats": list(formats)}
        return AssetTask(path, source, AppTextures.output(path), options, functools.partial(self.tool.texture, source, formats=formats, profile=profile))
