import shutil
from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.folders import Folders
from haylen.model.core_contributions import CoreContributions
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.product_licenses import ProductLicenses


class DesktopProductFiles:
    """Places the binaries and files that the plugins of a Windows or Linux app put into its product, with the notices of what the app ships: the libraries with the native libraries of the app, which Windows finds beside the executable and Linux in the folder `lib` of the app, and the helper executables, the files and the licenses in a folder that the project installs into the folder of the app, with the licenses under `licenses/`. No two of them, and none of them and a file of the app, take one path."""

    @staticmethod
    def folder(folders: ProductFolders) -> Path:
        """The folder of a product with the files that the project installs into the folder of the app."""
        return folders.build / "product"

    @staticmethod
    def place(product: ResolvedProduct, app: DesktopApp, native: Path, folder: Path) -> None:
        """Copies the libraries into `native`, beside the native libraries of the app, and every other file into `folder`, which it empties first."""
        Folders.remove(folder)
        folder.mkdir(parents=True)
        project = product.primary
        windows = project.platform == "windows"
        own = {f"{app.executable}.exe", "app", ProductLicenses.FOLDER} if windows else {app.executable, "app", "lib", ProductLicenses.FOLDER}
        taken = {name: ("the app", False) for name in own}
        libraries = {path.name: ("a native library of the app", False) for path in native.iterdir()}
        if windows:
            taken |= libraries

        for library in ProductContributions.libraries(project):
            DesktopProductFiles.claim(taken if windows else libraries, library.name, CoreContributions.PRODUCT_LIBRARY, library)
            shutil.copy2(library.source, native / library.name)
        for helper in ProductContributions.helpers(project):
            if windows and not helper.name.endswith(".exe"):
                raise InvalidManifestError(f'The "helperExecutable" "{helper.name}" of {DesktopProductFiles.owners(helper)} is no Windows executable. Give it a name that ends in ".exe" for Windows.')
            DesktopProductFiles.claim(taken, helper.name, CoreContributions.HELPER_EXECUTABLE, helper)
            DesktopProductFiles.copy(helper.source, folder / helper.name, executable=True)
        for item in ProductContributions.files(project):
            DesktopProductFiles.claim(taken, item.name, CoreContributions.PRODUCT_FILE, item)
            DesktopProductFiles.copy(item.source, folder / item.name, executable=False)
        for relative, content in ProductLicenses.files(product).items():
            path = folder / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)

    @staticmethod
    def claim(taken: dict[str, tuple[str, bool]], path: str, kind: str, placed: ProductContributions.Placed) -> None:
        """Takes the first name of a path of the folder of the app for a contribution, or fails with the one that holds it. The files of plugins share the folders that hold them."""
        name, separator, _ = path.partition("/")
        owner = f'the "{kind}" "{path}" of {DesktopProductFiles.owners(placed)}'
        holder = taken.get(name)
        if holder is not None and not (separator and holder[1]):
            raise InvalidManifestError(f'The product cannot hold {owner}, since {holder[0]} takes "{name}". Give one of them another name.')
        taken[name] = (owner, bool(separator))

    @staticmethod
    def copy(source: Path, destination: Path, executable: bool) -> None:
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)
        if executable:
            destination.chmod(destination.stat().st_mode | 0o111)

    @staticmethod
    def owners(placed: ProductContributions.Placed) -> str:
        return " and ".join(f'the plugin "{owner}"' for owner in placed.owners)
