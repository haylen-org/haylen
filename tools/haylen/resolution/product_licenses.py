import json
from collections.abc import Iterator
from pathlib import Path

from haylen.model.resolved_product import ResolvedProduct
from haylen.model.resolved_project import ResolvedProject
from haylen.model.sdk_license import SdkLicense
from haylen.model.sdk_slice import SdkSlice
from haylen.resolution.product_contributions import ProductContributions


class ProductLicenses:
    """The notices that a product carries, which every backend places at the paths it gives: the texts of the licenses of what the app links from the engine and of what its plugins bring, with the index that `haylen.system` reads them by. The Lua layer brings its licenses only into an app that runs Lua, and an optional plugin of the engine only into an app that links it."""

    FOLDER = "licenses"
    # The folder of the texts of the engine, so a plugin never takes the name of one.
    ENGINE = "haylen"

    @staticmethod
    def files(product: ResolvedProduct, runtime: str = SdkSlice.RUNTIME) -> dict[str, bytes]:
        """The files by their paths in the product, with the licenses of the engine first. The library `runtime` is the one that runs the app, which a server replaces with its own."""
        files: dict[str, bytes] = {}
        entries: list[dict[str, str]] = []
        for project in product.projects:
            for entry in ProductLicenses.linked(project, runtime):
                file = f"{ProductLicenses.ENGINE}/{Path(entry.file).name}"
                if f"{ProductLicenses.FOLDER}/{file}" not in files:
                    files[f"{ProductLicenses.FOLDER}/{file}"] = project.sdk.manifest.path(entry.file).read_bytes()
                    entries.append({"name": entry.name, "license": entry.license, "file": file})
        for notice in ProductContributions.licenses(product.primary):
            file = f"{notice.name}{notice.source.suffix or '.txt'}"
            files[f"{ProductLicenses.FOLDER}/{file}"] = notice.source.read_bytes()
            entries.append({"name": notice.name, "license": notice.license, "file": file})
        files[f"{ProductLicenses.FOLDER}/{SdkLicense.INDEX}"] = (json.dumps(entries, indent=4, ensure_ascii=False) + "\n").encode()
        return files

    @staticmethod
    def linked(project: ResolvedProject, runtime: str) -> Iterator[SdkLicense]:
        """The licenses of what the program of a project links from the slice of its SDK."""
        libraries = {SdkSlice.ENGINE, runtime} | ({SdkSlice.LUA} if project.app.runs_lua else set())
        plugins = {plugin.id for plugin in project.built_in_plugins}
        return (entry for entry in project.sdk.slice.licenses if libraries.intersection(entry.libraries) or plugins.intersection(entry.plugins))
