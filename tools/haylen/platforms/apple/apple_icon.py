from types import MappingProxyType

from haylen.content.icon_set import IconSet


class AppleIcon:
    """The pictures of the icon of an app in the asset catalog of each Apple platform, by their paths in the project. The iPhone, the iPad and the Vision Pro cut the icon themselves, a Mac shows the shape that the picture has, and the Apple TV and the Vision Pro move the layers of the icon apart."""

    CATALOG = "Assets.xcassets"
    MAC_SIZES = (16, 32, 128, 256, 512)
    # The images of the layers of the icon of the Apple TV on the home screen and in the App Store.
    TV_ICONS = MappingProxyType({("app-icon", ""): (400, 240), ("app-icon", "@2x"): (800, 480), ("app-icon-store", ""): (1280, 768)})
    TV_SHELVES = MappingProxyType({("top-shelf", ""): (1920, 720), ("top-shelf", "@2x"): (3840, 1440), ("top-shelf-wide", ""): (2320, 720), ("top-shelf-wide", "@2x"): (4640, 1440)})
    # The share of the height of the icon of the Apple TV and of its shelves that the icon takes, and the largest square inside the round icon of the Vision Pro.
    TV_SHARE = 0.8
    SHELF_SHARE = 0.5
    ROUND_SHARE = 0.7

    @staticmethod
    def pictures(folder: str) -> dict[str, IconSet.Picture]:
        """The pictures of the target folder of the template, such as `ios`."""
        catalog, layer = AppleIcon.CATALOG, IconSet.Layer
        if folder == "macos":
            icon = f"{catalog}/app-icon.appiconset"
            scales = [(size, suffix, size * scale) for size in AppleIcon.MAC_SIZES for suffix, scale in (("", 1), ("@2x", 2))]
            return {f"{icon}/icon-{size}{suffix}.png": IconSet.Picture(layer.ICON, pixels, pixels, IconSet.GRID, IconSet.CORNER) for size, suffix, pixels in scales}
        if folder == "tvos":
            brand = f"{catalog}/app-icon.brandassets"
            pictures = {}
            for (name, suffix), (width, height) in AppleIcon.TV_ICONS.items():
                stack = f"{brand}/{name}.imagestack"
                pictures[f"{stack}/back.imagestacklayer/Content.imageset/back{suffix}.png"] = IconSet.Picture(layer.BACK, width, height)
                pictures[f"{stack}/front.imagestacklayer/Content.imageset/front{suffix}.png"] = IconSet.Picture(layer.FRONT, width, height, AppleIcon.TV_SHARE, IconSet.CORNER)
            for (name, suffix), (width, height) in AppleIcon.TV_SHELVES.items():
                pictures[f"{brand}/{name}.imageset/shelf{suffix}.png"] = IconSet.Picture(layer.WHOLE, width, height, AppleIcon.SHELF_SHARE, IconSet.CORNER)
            return pictures
        if folder == "visionos":
            stack = f"{catalog}/app-icon.solidimagestack"
            return {
                f"{stack}/back.solidimagestacklayer/Content.imageset/back.png": IconSet.Picture(layer.BACK, 1024, 1024),
                f"{stack}/front.solidimagestacklayer/Content.imageset/front.png": IconSet.Picture(layer.FRONT, 1024, 1024, AppleIcon.ROUND_SHARE, IconSet.CORNER),
            }
        return {f"{catalog}/app-icon.appiconset/icon-1024.png": IconSet.Picture(layer.WHOLE, 1024, 1024)}
