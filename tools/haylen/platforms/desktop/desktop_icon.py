import struct
from collections.abc import Mapping
from pathlib import Path

from haylen.content.icon_set import IconSet
from haylen.core.file_suffix import FileSuffix
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_icon import AppIcon
from haylen.model.resolved_product import ResolvedProduct


class DesktopIcon:
    """The icon of a Windows or Linux app: the icon file of the executable and of the installer with the logos of the MSIX package on Windows, and the icons of the desktop entry on Linux, whose scalable one is the SVG document of the app when its icon is one."""

    FOLDER = "resources/icons"
    LINUX_SIZES = (16, 24, 32, 48, 64, 128, 256, 512)
    SCALABLE = f"{FOLDER}/app.svg"
    WINDOWS = "resources/app.ico"
    WINDOWS_SIZES = (16, 20, 24, 32, 40, 48, 64, 256)
    # The logos of the MSIX package by their names in its folder.
    LOGOS = (("square-44", 44), ("store-logo", 50), ("square-150", 150))

    @staticmethod
    def pictures(platform: str) -> dict[str, IconSet.Picture]:
        if platform == "linux":
            sizes = {f"{DesktopIcon.FOLDER}/{size}.png": size for size in DesktopIcon.LINUX_SIZES}
        else:
            sizes = {f"{DesktopIcon.WINDOWS}/{size}": size for size in DesktopIcon.WINDOWS_SIZES}
            sizes |= {f"resources/msix/assets/{name}.png": size for name, size in DesktopIcon.LOGOS}
        return {path: IconSet.Picture(IconSet.Layer.ICON, size, size, corner=IconSet.CORNER) for path, size in sizes.items()}

    @staticmethod
    def files(context: ToolingContext, product: ResolvedProduct) -> dict[str, bytes | None]:
        """The files of the icon by their paths in the project, where a file without content leaves the project, or none for an app without an icon."""
        drawn = IconSet(context, product).draw(DesktopIcon.pictures(product.platform))
        if not drawn:
            return {}
        if product.platform == "windows":
            sizes = {size: drawn.pop(f"{DesktopIcon.WINDOWS}/{size}") for size in DesktopIcon.WINDOWS_SIZES}
            return {DesktopIcon.WINDOWS: DesktopIcon.icon_file(sizes), **{path: file.read_bytes() for path, file in drawn.items()}}
        image = AppIcon.of(product.app).image
        return {DesktopIcon.SCALABLE: image.read_bytes() if FileSuffix.of(image) == ".svg" else None, **{path: file.read_bytes() for path, file in drawn.items()}}

    @staticmethod
    def icon_file(images: Mapping[int, Path]) -> bytes:
        """The icon file of Windows with a PNG image of each size, whose side of 256 pixels the format writes as 0."""
        header = struct.pack("<HHH", 0, 1, len(images))
        contents = [path.read_bytes() for path in images.values()]
        offset = len(header) + 16 * len(images)
        for size, content in zip(images, contents, strict=True):
            header += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(content), offset)
            offset += len(content)
        return header + b"".join(contents)
