from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_colors import AppColors
from haylen.model.app_manifest import AppManifest


@dataclass(frozen=True)
class AppIcon:
    """The icon of an app, which the key `icon` of `haylen.json` names by paths relative to the app folder: the square picture that every platform shows, the picture without its background for the platforms whose icons have layers, the background, a color or a picture, which is the background of the splash without one, and the silhouette that Android colors, which is the shape of the picture without its background when the app gives none."""

    KEY = "icon"

    image: Path
    foreground: Path | None
    background: Path | None
    color: str
    monochrome: Path | None

    @staticmethod
    def of(app: AppManifest) -> AppIcon | None:
        """The icon of an app, or nothing for an app that names none."""
        given = app.document.get(AppIcon.KEY)
        if given is None:
            return None
        layers = {"image": given} if isinstance(given, str) else dict(given)
        background = layers.pop("background", None)
        color = background if background is not None and background.startswith("#") else AppColors.splash_background(app)
        if color is not background and background is not None:
            layers["background"] = background
        pictures = {name: AppIcon.picture(app, name, str(path)) for name, path in layers.items()}
        # A platform that asks for a background shows it whole, so the color of a transparent window covers it too.
        red, green, blue, _ = AppColors.components(color)
        return AppIcon(pictures["image"], pictures.get("foreground"), pictures.get("background"), f"#{red:02X}{green:02X}{blue:02X}", pictures.get("monochrome"))

    @staticmethod
    def picture(app: AppManifest, name: str, path: str) -> Path:
        found = app.folder / path
        if not found.is_file():
            key = f"{AppIcon.KEY}.{name}" if name != "image" or not isinstance(app.document[AppIcon.KEY], str) else AppIcon.KEY
            raise InvalidManifestError(
                f'The key "{key}" of `{app.origin}` names `{Repository.shown(found)}`, which does not exist. Give it the path of a picture relative to the app folder.', origin=app.origin
            )
        return found

    @property
    def front(self) -> Path:
        """The picture that lies over the background where a platform shows them as layers."""
        return self.foreground or self.image

    @property
    def silhouette(self) -> Path | None:
        """The picture whose shape Android colors, or nothing for an icon that is one whole picture, whose shape is a square."""
        return self.monochrome or self.foreground

    @property
    def files(self) -> dict[str, Path]:
        pictures = {"image": self.image, "foreground": self.foreground, "background": self.background, "monochrome": self.monochrome}
        return {name: path for name, path in pictures.items() if path is not None}
