import re
import shutil

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_category import AppCategory
from haylen.model.build_product import BuildProduct
from haylen.model.package_request import PackageRequest
from haylen.platforms.desktop.appimage_tools import AppImageTools
from haylen.platforms.desktop.debian_dependencies import DebianDependencies
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.inno_setup import InnoSetup
from haylen.platforms.desktop.linux_entries import LinuxEntries
from haylen.resolution.system_libraries import SystemLibraries
from haylen.toolchains.path_tool import PathTool


class DesktopInstaller:
    """The package format `installer`, which packs the Release build of an app with CPack as the installer of its platform: the Inno Setup installer of Windows, or the `.deb` and the AppImage of Linux."""

    FORMAT = "installer"
    PACKAGES = (".exe", ".deb", ".AppImage")
    # The AppImage generator of CPack, which the Linux installer packs with, came with CMake 4.2.
    APPIMAGE_CPACK = (4, 2)
    # The `.deb` lists the libraries of the system that the app links, which this tool of Debian finds.
    DEBIAN_TOOL = PathTool(DebianDependencies.TOOL, 'Install it with the package "dpkg-dev", such as with "apt install dpkg-dev".')

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        if request.options:
            raise InvalidOptionError(f'The format "{DesktopInstaller.FORMAT}" takes no options.')
        resolved = product.prepared.product
        folders = product.prepared.folders
        if resolved.platform == "linux":
            DesktopInstaller.require_categories(product)
            DesktopInstaller.DEBIAN_TOOL.require()
            DesktopInstaller.require_appimage_generator(self.context.process.capture(["cpack", "--version"]))
        tools = [f"-DCPACK_INNOSETUP_EXECUTABLE={InnoSetup.compiler(self.context)}"] if resolved.platform == "windows" else self.linux_options(product)
        staging = folders.root / "packages"
        Folders.remove(staging)
        self.context.terminal.step(f"Packaging `{Repository.shown(resolved.app.folder)}` for {resolved.platform.capitalize()} with CPack")
        configuration = CMakeTree.of_product(self.context, folders).folder / "CPackConfig.cmake"
        self.context.process.run(["cpack", "--config", configuration, "-C", "Release", "-B", staging, *tools])

        request.output.mkdir(parents=True, exist_ok=True)
        packaged = []
        for package in sorted(path for path in staging.iterdir() if path.is_file() and path.suffix in DesktopInstaller.PACKAGES):
            shutil.copy2(package, request.output / package.name)
            packaged.append(str(request.output / package.name))
        if not packaged:
            raise BuildError(f"CPack made no package in `{Repository.shown(staging)}`. Its output in the log of the command shows why.")
        return tuple(packaged)

    def linux_options(self, product: BuildProduct) -> list[str]:
        resolved = product.prepared.product
        layout = DesktopLayout.of(resolved.platform, DesktopApp.of_product(resolved), product.path)
        minimum = str(resolved.primary.minimum_system_version.value)
        required = SystemLibraries.packages(resolved.primary)["Depends"]
        depends = DebianDependencies.find(self.context, layout.folder, layout.libraries, minimum, required, product.prepared.folders.root / "dependencies")
        return [f"-DCPACK_DEBIAN_PACKAGE_DEPENDS={depends}", *AppImageTools.ensure(self.context).cpack_options()]

    @staticmethod
    def require_categories(product: BuildProduct) -> None:
        """Stops the Linux installer of an app whose desktop entry lists no categories, since the AppImage tool refuses such an entry."""
        app = product.prepared.product.app
        entry = (product.prepared.folders.project / LinuxEntries.ENTRY).read_text(encoding="utf-8")
        if LinuxEntries.has_categories(entry):
            return
        values = ", ".join(f'"{category.value}"' for category in AppCategory)
        raise InvalidManifestError(
            f'The Linux installer holds an AppImage, which needs the category of the app, and `{app.origin}` names none. Add "category" to it with one of {values}.',
            origin=app.origin,
        )

    @staticmethod
    def require_appimage_generator(version: str) -> None:
        """Stops the Linux installer when the CPack of this machine, whose `--version` answer is the text, comes from a CMake older than the AppImage generator."""
        found = re.search(r"(\d+)\.(\d+)", version)
        if found is not None and (int(found.group(1)), int(found.group(2))) >= DesktopInstaller.APPIMAGE_CPACK:
            return
        needed = ".".join(str(part) for part in DesktopInstaller.APPIMAGE_CPACK)
        shown = found.group(0) if found is not None else "of an unknown version"
        raise MissingToolchainError(
            f'The Linux installer holds an AppImage, which the AppImage generator of CPack makes from CMake {needed} on, and the "cpack" of this machine is {shown}. Install a newer CMake, such as with "pip install cmake", and package the app again.'
        )
