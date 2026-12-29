from pathlib import Path

from haylen.content.icon_set import IconSet
from haylen.core.tooling_context import ToolingContext
from haylen.model.resolved_product import ResolvedProduct


class WebIcon:
    """The icon of a site: the one of the tab of the browser, the one of the home screen of an iPhone, and the icons of the web app manifest, whose maskable one a system cuts in its own shape."""

    PAGE = "icon-192.png"
    TOUCH = "apple-touch-icon.png"
    MANIFEST = (("icon-192.png", 192, "any"), ("icon-512.png", 512, "any"), ("icon-maskable-512.png", 512, "maskable"))
    # The share of a maskable icon that every shape of a system shows.
    MASKABLE_SHARE = 0.8

    @staticmethod
    def pictures() -> dict[str, IconSet.Picture]:
        layer = IconSet.Layer
        pictures = {WebIcon.TOUCH: IconSet.Picture(layer.WHOLE, 180, 180)}
        for name, size, purpose in WebIcon.MANIFEST:
            maskable = purpose == "maskable"
            pictures[name] = IconSet.Picture(layer.WHOLE, size, size, WebIcon.MASKABLE_SHARE) if maskable else IconSet.Picture(layer.ICON, size, size, corner=IconSet.CORNER)
        return pictures

    @staticmethod
    def files(context: ToolingContext, product: ResolvedProduct) -> dict[str, Path]:
        return IconSet(context, product).draw(WebIcon.pictures())

    @staticmethod
    def manifest() -> list[dict[str, str]]:
        """The icons of the web app manifest."""
        return [{"src": name, "sizes": f"{size}x{size}", "type": "image/png", "purpose": purpose} for name, size, purpose in WebIcon.MANIFEST]

    @staticmethod
    def links() -> list[str]:
        """The links to the icons in the head of the page."""
        return [f'<link rel="icon" type="image/png" sizes="192x192" href="{WebIcon.PAGE}">', f'<link rel="apple-touch-icon" href="{WebIcon.TOUCH}">']
