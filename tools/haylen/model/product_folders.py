import hashlib
from dataclasses import dataclass
from pathlib import Path

from haylen.core.repository import Repository


@dataclass(frozen=True)
class ProductFolders:
    """The folders of one product of an app under `build/apps/<app>-<hash>/<product>/`, which no other app, target, build profile or configuration shares: the generated project, the trees and caches of the native tools and the built products. The app folder holds none of them, so they are disposable and a clean build makes them again."""

    root: Path

    @staticmethod
    def app_folder(app: Path) -> Path:
        """The build folder of an app, named after its folder and a hash of its path, so apps whose folders share a name never share builds."""
        return Repository.APPS / f"{app.name}-{hashlib.sha256(str(app.resolve()).encode()).hexdigest()[:8]}"

    @staticmethod
    def imported(app: Path) -> Path:
        """The import cache of an app, which every product of the app shares: the files that the tooling compiles and converts from the sources of the package, such as the shader packages of `content/shaders`, by their package paths, which the package carries next to its other files."""
        return ProductFolders.app_folder(app) / "imported"

    @staticmethod
    def prepared(app: Path, platform: str | None) -> Path:
        """The assets that the model tool prepared for the packages of an app on a platform, or for a package without a target, by their package paths, which every product of the platform shares."""
        return ProductFolders.app_folder(app) / "prepared" / (platform or "any")

    @staticmethod
    def of(app: Path, identity: str) -> ProductFolders:
        return ProductFolders(ProductFolders.app_folder(app) / identity)

    @property
    def project(self) -> Path:
        return self.root / "project"

    @property
    def build(self) -> Path:
        return self.root / "build"

    @property
    def products(self) -> Path:
        return self.root / "products"

    @property
    def symbols(self) -> Path:
        """The symbol files of a Release build, with the line tables of the app and of the engine, which crash reports read and which never ship."""
        return self.root / "symbols"

    @property
    def shaders(self) -> Path:
        """The folder that holds `haylen-shaders` with the shader packages of 3D that the content tool writes for the features of 3D of the app, which the package of the product carries."""
        return self.root / "shaders"

    @property
    def device_shaders(self) -> Path:
        """The shader packages of the app and its plugins with the Metal libraries of the kind of device of an Apple product, by their package paths."""
        return self.root / "device-shaders"

    @property
    def package(self) -> Path:
        """The staged copy of the package, with every plugin at `plugins/<id>/`."""
        return self.root / "package"

    @property
    def processed(self) -> Path:
        """The files that the importers, compilers and asset processors of the tool extensions of the plugins wrote for the package of the product, by their package paths."""
        return self.root / "processed"
