from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.resolved_product import ResolvedProduct
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.product_licenses import ProductLicenses


class AndroidProductFiles:
    """The binaries and files that the plugins of an Android app put into its APK, with the notices of what the app ships: each library in the `jniLibs` of its ABI, where the linker of Android finds it, and the files and the licenses among the assets of the app, the licenses under `licenses/`, beside the package in `app/`, which they never enter."""

    JNI_LIBS = "app/src/main/jniLibs"
    ASSETS = "app/src/main/assets"
    # The folders of the assets that the app itself fills.
    RESERVED = frozenset({"app", ProductLicenses.FOLDER})

    @staticmethod
    def files(product: ResolvedProduct) -> dict[str, Path | bytes]:
        """The files by their paths in the generated project."""
        files: dict[str, Path | bytes] = {}
        for project in product.projects:
            for library in ProductContributions.libraries(project):
                files[f"{AndroidProductFiles.JNI_LIBS}/{project.target.abi}/{library.name}"] = library.source
        for item in ProductContributions.files(product.primary):
            folder = item.name.split("/", 1)[0]
            if folder in AndroidProductFiles.RESERVED:
                owners = " and ".join(f'the plugin "{owner}"' for owner in item.owners)
                raise InvalidManifestError(f'The "productFile" "{item.name}" of {owners} lies in the assets folder "{folder}", which the app fills itself. Give it another destination.')
            files[f"{AndroidProductFiles.ASSETS}/{item.name}"] = item.source
        files |= {f"{AndroidProductFiles.ASSETS}/{relative}": content for relative, content in ProductLicenses.files(product).items()}
        return files
