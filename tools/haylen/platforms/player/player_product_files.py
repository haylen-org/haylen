import shutil
from pathlib import Path
from types import MappingProxyType

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.resolved_project import ResolvedProject
from haylen.native.product_binary import ProductBinary
from haylen.native.xc_framework import XcFramework
from haylen.pipeline.product_files import ProductFiles
from haylen.resolution.product_contributions import ProductContributions


class PlayerProductFiles:
    """The binaries and files that the plugins of an app put into its product, in the folder where the player loads their engine parts from, since the player of the SDK runs every app of this machine and its own folder takes nothing of one. A library lies beside the engine part that links it, and code that looks for a file or a helper executable next to the module that holds it finds it in the player as next to the executable of the app."""

    @staticmethod
    def types(platform: str) -> MappingProxyType[str, ContributionType]:
        """Every type of the core for the product but the launcher, since the player starts the app itself."""
        types = CoreContributions.product_types(frozenset({platform}), "the player finds beside the engine parts of the plugins")
        return MappingProxyType({name: kind for name, kind in types.items() if name != CoreContributions.LAUNCHER})

    @staticmethod
    def place(project: ResolvedProject, native: Path, folder: Path) -> None:
        """Copies the binaries and files into `folder`, which holds the engine parts and their list, where none takes the path of another one, of an engine part or of a native library of the app in `native`."""
        taken = ProductFiles.Paths(project.platform == "windows")
        for path in native.iterdir():
            taken.take(path.name, "a native library of the app")
        for path in folder.iterdir():
            taken.take(path.name, "an engine part of a plugin")

        for library in ProductContributions.libraries(project):
            source = PlayerProductFiles.source(project.platform, library)
            if project.platform == "macos" and not ProductBinary.is_dynamic(source):
                # Only the build of an app links a static library.
                continue
            name = source.name if source.is_dir() else library.name
            taken.take(name, ProductFiles.title(CoreContributions.PRODUCT_LIBRARY, library))
            if source.is_dir():
                shutil.copytree(source, folder / name, symlinks=True)
            else:
                shutil.copy2(source, folder / name)
        for helper in ProductContributions.helpers(project):
            taken.take(helper.name, ProductFiles.title(CoreContributions.HELPER_EXECUTABLE, helper))
            ProductFiles.copy(helper.source, folder / helper.name, executable=True)
        for item in ProductContributions.files(project):
            taken.take(item.name, ProductFiles.title(CoreContributions.PRODUCT_FILE, item))
            ProductFiles.copy(item.source, folder / item.name, executable=False)

    @staticmethod
    def source(platform: str, library: ProductContributions.Placed) -> Path:
        """The file or framework of a library for this machine, which an xcframework holds in its slice of macOS."""
        if platform != "macos" or library.source.suffix != ".xcframework":
            return library.source
        found = XcFramework.library(library.source, "macos", None)
        if found is None:
            raise InvalidManifestError(
                f'The xcframework of the {ProductContributions.title(CoreContributions.PRODUCT_LIBRARY, library)} has no slice of macOS. Ask its vendor for one that holds it, or leave "macos" out of the platforms of the contribution.'
            )
        return found
