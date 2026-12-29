from pathlib import Path

from haylen.content.icon_set import IconSet
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_icon import AppIcon
from haylen.model.resolved_product import ResolvedProduct


class AndroidIcon:
    """The launcher icon and the banner of an Android app: the layers of the adaptive icon, whose middle, 72 of their 108 units, holds the whole icon in the shape that the launcher gives it, and the banner of the home screen of a TV."""

    RESOURCES = "app/src/main/res"
    LAYER = 432
    VISIBLE_SHARE = 72 / 108
    BANNER_SHARE = 0.7
    FOREGROUND = f"{RESOURCES}/drawable-nodpi/ic_launcher_foreground.png"
    BACKGROUND = f"{RESOURCES}/drawable-nodpi/ic_launcher_background.png"
    MONOCHROME = f"{RESOURCES}/drawable-nodpi/ic_launcher_monochrome.png"
    BANNER = f"{RESOURCES}/drawable-xxxhdpi/banner.png"
    ICON = f"{RESOURCES}/mipmap-anydpi/ic_launcher.xml"
    COLOR = f"{RESOURCES}/values/ic_launcher.xml"
    # The drawings of the template, whose names the pictures of the app take.
    REPLACED = tuple(f"app/src/main/res/drawable/{name}.xml" for name in ("ic_launcher_foreground", "ic_launcher_monochrome", "banner"))

    @staticmethod
    def pictures(icon: AppIcon | None) -> dict[str, IconSet.Picture]:
        layer, side = IconSet.Layer, AndroidIcon.LAYER
        pictures = {
            AndroidIcon.FOREGROUND: IconSet.Picture(layer.FRONT, side, side, AndroidIcon.VISIBLE_SHARE),
            AndroidIcon.BANNER: IconSet.Picture(layer.WHOLE, 640, 360, AndroidIcon.BANNER_SHARE, IconSet.CORNER),
        }
        if icon is not None and icon.background is not None:
            pictures[AndroidIcon.BACKGROUND] = IconSet.Picture(layer.BACK, side, side)
        if icon is not None and icon.silhouette is not None:
            pictures[AndroidIcon.MONOCHROME] = IconSet.Picture(layer.SILHOUETTE, side, side, AndroidIcon.VISIBLE_SHARE)
        return pictures

    @staticmethod
    def files(context: ToolingContext, product: ResolvedProduct) -> dict[str, bytes | Path]:
        """The resources of the icon by their paths in the project, or none for an app without an icon."""
        icon = AppIcon.of(product.app)
        drawn = IconSet(context, product).draw(AndroidIcon.pictures(icon))
        if icon is None:
            return {}
        layers = [
            f'    <background android:drawable="{"@drawable" if icon.background is not None else "@color"}/ic_launcher_background" />',
            '    <foreground android:drawable="@drawable/ic_launcher_foreground" />',
        ]
        if icon.silhouette is not None:
            layers.append('    <monochrome android:drawable="@drawable/ic_launcher_monochrome" />')
        adaptive = AndroidIcon.xml('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">', layers, "</adaptive-icon>")
        color = AndroidIcon.xml("<resources>", [f'    <color name="ic_launcher_background">{icon.color.replace("#", "#FF")}</color>'], "</resources>")
        return {AndroidIcon.ICON: adaptive, AndroidIcon.COLOR: color, **drawn}

    @staticmethod
    def xml(start: str, lines: list[str], end: str) -> bytes:
        return "\n".join(['<?xml version="1.0" encoding="utf-8"?>', start, *lines, end, ""]).encode()
