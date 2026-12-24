import shutil
from collections.abc import Iterable
from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.folders import Folders
from haylen.model.core_contributions import CoreContributions
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.sdk_slice import SdkSlice
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.product_licenses import ProductLicenses


class ProductFiles:
    """Places the binaries and files that the plugins of an app put into its product for Windows or Linux, with the notices of what the app ships: the libraries with the native libraries of the app, and the helper executables, the files and the licenses in a folder that the project installs into the folder of the app, with the licenses under `licenses/`. No two of them, and none of them and a file of the app, take one path, which Windows compares without the case of its letters."""

    class Paths:
        """The paths of a folder that files take, each with its owner, where a file neither takes the path of another one nor lies inside it."""

        def __init__(self, windows: bool) -> None:
            self.windows = windows
            self.files: dict[str, str] = {}
            self.folders: dict[str, str] = {}

        def take(self, path: str, owner: str) -> None:
            """Takes a path for its owner, or fails with the one that holds it or a folder of it."""
            parts = (path.casefold() if self.windows else path).split("/")
            levels = ["/".join(parts[: count + 1]) for count in range(len(parts))]
            for count, level in enumerate(levels):
                holder = self.files.get(level) or (self.folders.get(level) if level == levels[-1] else None)
                if holder is not None:
                    held = "/".join(path.split("/")[: count + 1])
                    raise InvalidManifestError(f'The product cannot hold {owner}, since {holder} takes "{held}". Give one of them another name.')
            self.files[levels[-1]] = owner
            for level in levels[:-1]:
                self.folders.setdefault(level, owner)

    @staticmethod
    def folder(folders: ProductFolders) -> Path:
        """The folder of a product with the files that the project installs into the folder of the app."""
        return folders.build / "product"

    @staticmethod
    def place(product: ResolvedProduct, own: Iterable[str], native: Path, folder: Path, *, beside: bool, runtime: str = SdkSlice.RUNTIME) -> None:
        """Copies the libraries into `native`, beside the native libraries of the app, and every other file into `folder`, which it empties first. The names of `own` belong to the app, `beside` tells that the libraries lie next to the executable and so share its folder with the other files, and `runtime` is the library of the engine that runs the app."""
        Folders.remove(folder)
        folder.mkdir(parents=True)
        project = product.primary
        windows = project.platform == "windows"
        taken = ProductFiles.Paths(windows)
        for name in own:
            taken.take(name, "the app")
        libraries = taken if beside else ProductFiles.Paths(windows)
        for path in native.iterdir():
            libraries.take(path.name, "a native library of the app")

        for library in ProductContributions.libraries(project):
            libraries.take(library.name, ProductFiles.title(CoreContributions.PRODUCT_LIBRARY, library))
            shutil.copy2(library.source, native / library.name)
        for helper in ProductContributions.helpers(project):
            title = ProductFiles.title(CoreContributions.HELPER_EXECUTABLE, helper)
            if windows and not helper.name.endswith(".exe"):
                raise InvalidManifestError(f'{title[0].upper()}{title[1:]} is no Windows executable. Give it a name that ends in ".exe" for Windows.')
            taken.take(helper.name, title)
            ProductFiles.copy(helper.source, folder / helper.name, executable=True)
        for item in ProductContributions.files(project):
            taken.take(item.name, ProductFiles.title(CoreContributions.PRODUCT_FILE, item))
            ProductFiles.copy(item.source, folder / item.name, executable=False)
        for relative, content in ProductLicenses.files(product, runtime).items():
            path = folder / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)

    @staticmethod
    def missing(folder: Path, installed: Path) -> list[str]:
        """The paths of the files of `folder` that the installed folder of the app lacks."""
        files = sorted(path.relative_to(folder) for path in folder.rglob("*") if path.is_file()) if folder.is_dir() else []
        return [file.as_posix() for file in files if not (installed / file).is_file()]

    @staticmethod
    def copy(source: Path, destination: Path, executable: bool) -> None:
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, destination)
        if executable:
            destination.chmod(destination.stat().st_mode | 0o111)

    @staticmethod
    def title(kind: str, placed: ProductContributions.Placed) -> str:
        return f"the {ProductContributions.title(kind, placed)}"
