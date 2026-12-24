from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.resolved_project import ResolvedProject
from haylen.native.product_binary import ProductBinary


class ProductContributions:
    """The binaries and files that the plugins of a project put into its product, the contributions `productLibrary`, `helperExecutable`, `productFile`, `launcher` and `license`, with the file of each for the one architecture of the project. The resolution checks them once, so every backend places files that exist and binaries that run on its target."""

    # The bundles of Apple platforms that a binary may be, which are folders.
    BUNDLES = frozenset({".framework", ".xcframework"})

    @dataclass(frozen=True)
    class Placed:
        """A file that the product carries under a name or a path of the product, with the plugins that give it."""

        name: str
        source: Path
        owners: tuple[str, ...]

    @dataclass(frozen=True)
    class Notice(Placed):
        """The text of a license that plugins bring, with the SPDX name of the license."""

        license: str

    @staticmethod
    def check(project: ResolvedProject) -> None:
        """Fails on a binary without a file for the architecture of the project, a file that does not exist, a binary that `ProductBinary` refuses for the target and a launcher that names no helper executable of its plugin. The backend of an Apple platform checks the slice that it takes of an xcframework, which only it tells apart."""
        target = project.target
        for kind in (CoreContributions.PRODUCT_LIBRARY, CoreContributions.HELPER_EXECUTABLE):
            for binary in ProductContributions.binaries(project, kind):
                if binary.source.suffix != ".xcframework":
                    ProductBinary.check(binary.source, target, ProductContributions.title(kind, binary))
        ProductContributions.files(project)
        ProductContributions.licenses(project)
        ProductContributions.launcher(project)

    @staticmethod
    def libraries(project: ResolvedProject) -> tuple[ProductContributions.Placed, ...]:
        return ProductContributions.binaries(project, CoreContributions.PRODUCT_LIBRARY)

    @staticmethod
    def helpers(project: ResolvedProject) -> tuple[ProductContributions.Placed, ...]:
        return ProductContributions.binaries(project, CoreContributions.HELPER_EXECUTABLE)

    @staticmethod
    def binaries(project: ResolvedProject, kind: str) -> tuple[ProductContributions.Placed, ...]:
        architecture = project.target.architecture
        placed = []
        for contribution in project.of_type(kind):
            name = str(contribution.field("name"))
            files = contribution.field("files")
            relative = contribution.field("file") if files is None else files.get(architecture)
            if relative is None:
                raise InvalidManifestError(
                    f'The "{kind}" "{name}" of {ProductContributions.owners(contribution)} has no file for the architecture "{architecture}" of the target "{project.target.name}". Add it to its "files" in {ProductContributions.origins(contribution)}.'
                )
            placed.append(ProductContributions.Placed(name, ProductContributions.source(contribution, kind, str(relative)), contribution.owners))
        return tuple(placed)

    @staticmethod
    def files(project: ResolvedProject) -> tuple[ProductContributions.Placed, ...]:
        """The files of `productFile` by their paths in the folder of the app."""
        kind = CoreContributions.PRODUCT_FILE
        return tuple(ProductContributions.Placed(str(item.field("destination")), ProductContributions.source(item, kind, str(item.field("file"))), item.owners) for item in project.of_type(kind))

    @staticmethod
    def licenses(project: ResolvedProject) -> tuple[ProductContributions.Notice, ...]:
        kind = CoreContributions.LICENSE
        return tuple(
            ProductContributions.Notice(str(item.field("name")), ProductContributions.source(item, kind, str(item.field("file"))), item.owners, str(item.field("license")))
            for item in project.of_type(kind)
        )

    @staticmethod
    def launcher(project: ResolvedProject) -> str | None:
        """The name of the helper executable that starts the app, or nothing when the app starts by itself."""
        launchers = project.of_type(CoreContributions.LAUNCHER)
        if not launchers:
            return None
        (launcher,) = launchers
        executable = str(launcher.field("executable"))
        helpers = {helper.name: helper.owners for helper in ProductContributions.helpers(project)}
        if launcher.owners[0] not in helpers.get(executable, ()):
            raise InvalidManifestError(
                f'The "launcher" of {ProductContributions.owners(launcher)} names "{executable}", which is no "helperExecutable" of the plugin. Add the executable as a "helperExecutable" in {ProductContributions.origins(launcher)}.'
            )
        return executable

    @staticmethod
    def source(contribution: MergedContribution, kind: str, relative: str) -> Path:
        path = contribution.folders[0] / relative
        if not path.is_file() and not (path.suffix in ProductContributions.BUNDLES and path.is_dir()):
            raise InvalidManifestError(
                f'The "{kind}" of {ProductContributions.owners(contribution)} names the file `{Repository.shown(path)}`, which does not exist. Check its path in {ProductContributions.origins(contribution)}, relative to the plugin folder.'
            )
        return path

    @staticmethod
    def title(kind: str, placed: ProductContributions.Placed) -> str:
        owners = " and ".join(f'the plugin "{owner}"' for owner in placed.owners)
        return f'"{kind}" "{placed.name}" of {owners}'

    @staticmethod
    def owners(contribution: MergedContribution) -> str:
        return " and ".join(f'the plugin "{owner}"' for owner in contribution.owners)

    @staticmethod
    def origins(contribution: MergedContribution) -> str:
        return " and ".join(f"`{origin}`" for origin in contribution.origins)
