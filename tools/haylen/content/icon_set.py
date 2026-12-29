import hashlib
import json
from collections.abc import Mapping
from dataclasses import dataclass
from enum import Enum, auto
from pathlib import Path

from haylen.content.model_tool import ModelTool
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_icon import AppIcon
from haylen.model.configuration import Configuration
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct


class IconSet:
    """Draws the icon of an app in every size and shape that a platform asks for, with the model tool, from the pictures of the key `icon` of `haylen.json`. The pictures lie in the build folder of the app under a name of everything that makes them, which every product of the app shares, so only a changed icon draws again."""

    # The round of the corners of the icons of a desktop, and the share of a macOS icon that its picture takes, both of the grid that Apple gives its icons.
    CORNER = 0.2237
    GRID = 824 / 1024
    # The picture that `haylen app new` gives an app.
    STARTER = Repository.ROOT / "templates" / "common" / "icon.svg"

    class Layer(Enum):
        """What a picture of a set shows: the icon alone, the icon over its background, the background alone, the layer over the background, or the silhouette."""

        ICON = auto()
        WHOLE = auto()
        BACK = auto()
        FRONT = auto()
        SILHOUETTE = auto()

    @dataclass(frozen=True)
    class Picture:
        """A picture of a set: its layer, its size in pixels, and the share of its shorter side and the round of the corners that the icon in it takes."""

        layer: IconSet.Layer
        width: int
        height: int
        share: float = 1.0
        corner: float = 0.0

    def __init__(self, context: ToolingContext, product: ResolvedProduct) -> None:
        self.context = context
        self.product = product
        self.icon = AppIcon.of(product.app)

    def draw(self, pictures: Mapping[str, IconSet.Picture]) -> dict[str, Path]:
        """The files of the pictures by their paths in the project of a platform, or none for an app without an icon, whose project keeps the set of the template. A Release build that shows the icon of Haylen or of a new app warns, unless the `files` of the platform bring a set of the app."""
        self.warn(pictures)
        if self.icon is None:
            return {}
        assert self.product.model_tool is not None
        tool = ModelTool(self.context, self.product.model_tool)
        with self.product.model_tool.open("rb") as file:
            identity = hashlib.file_digest(file, "sha256").hexdigest()
        return {path: self.drawn(tool, identity, picture) for path, picture in pictures.items()}

    def drawn(self, tool: ModelTool, identity: str, picture: IconSet.Picture) -> Path:
        arguments = self.arguments(picture)
        hashed = hashlib.sha256(json.dumps([identity, [str(argument) for argument in arguments if not isinstance(argument, Path)]]).encode())
        for source in (argument for argument in arguments if isinstance(argument, Path)):
            hashed.update(source.read_bytes())
        target = ProductFolders.app_folder(self.product.app.folder) / "icons" / f"{hashed.hexdigest()[:24]}.png"
        if not target.is_file():
            with StagedFiles.folder(target.parent) as staged:
                tool.icon(staged / target.name, arguments, self.icon.image)
                StagedFiles.place(staged / target.name, target)
        return target

    def arguments(self, picture: IconSet.Picture) -> list[object]:
        """The options of the command `icon` of the model tool that draw a picture, where every path is a source of it."""
        icon, layer = self.icon, picture.layer
        arguments: list[object] = ["--width", str(picture.width), "--height", str(picture.height)]
        if layer in (IconSet.Layer.WHOLE, IconSet.Layer.BACK):
            arguments += ["--color", icon.color, *(["--cover", icon.background] if icon.background is not None else [])]
        shown = {IconSet.Layer.ICON: icon.image, IconSet.Layer.WHOLE: icon.image, IconSet.Layer.FRONT: icon.front, IconSet.Layer.SILHOUETTE: icon.silhouette}.get(layer)
        if shown is not None:
            arguments += ["--icon", shown, "--share", f"{picture.share:.4f}", "--corner", f"{picture.corner:.4f}"]
        if layer is IconSet.Layer.SILHOUETTE:
            arguments.append("--silhouette")
        return arguments

    def warn(self, pictures: Mapping[str, IconSet.Picture]) -> None:
        if self.product.configuration is not Configuration.RELEASE:
            return
        given = {destination for section in self.product.primary.settings.values() for destination in Frozen.thaw(section.get("files", {}))}
        if any(path == destination or path.startswith(f"{destination}/") for path in pictures for destination in given):
            return
        origin = self.product.app.origin
        if self.icon is None:
            self.context.terminal.warning(f'The app shows the icon of Haylen, since `{origin}` names no "{AppIcon.KEY}". Give it a square picture of 1024 pixels or an SVG document.')
        elif self.icon.image.read_bytes() == IconSet.STARTER.read_bytes():
            self.context.terminal.warning(
                f'The app shows the icon that every new app starts with, `{Repository.shown(self.icon.image)}`. Draw one for the app, which "{AppIcon.KEY}" of `{origin}` names.'
            )
