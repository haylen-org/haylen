from haylen.core.repository import Repository
from haylen.model.build_product import BuildProduct
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport


class GenericVerifier:
    """The checks of every built product, whatever its platform: the product exists and holds something, it has a component for every target of its product and only for those, every component and auxiliary file it declares exists, and the package of an app that draws in 3D carries its shader packages of 3D in `haylen-shaders`. The backend adds its own checks to the same report."""

    SOURCE = "core"
    # The shader package of 3D that every app that draws in 3D carries, whatever features it declares.
    MESH_PACKAGE = "haylen-shaders/mesh3d.shader"

    @staticmethod
    def verify(product: BuildProduct) -> VerificationReport:
        checks: list[VerificationCheck] = []
        shown = f"`{Repository.shown(product.path)}`"
        if not product.path.exists():
            checks.append(VerificationCheck.failed("product", f"The product {shown} does not exist, although the build succeeded.", GenericVerifier.SOURCE))
            return VerificationReport(checks=tuple(checks))
        empty = (product.path.is_dir() and not any(product.path.iterdir())) or (product.path.is_file() and product.path.stat().st_size == 0)
        if empty:
            checks.append(VerificationCheck.failed("product", f"The product {shown} is empty.", GenericVerifier.SOURCE))
        else:
            checks.append(VerificationCheck.passed("product", f"The product {shown} exists.", GenericVerifier.SOURCE))

        targets = {project.target for project in product.prepared.product.projects}
        covered = {component.target for component in product.components}
        missing = sorted(target.text for target in targets - covered)
        foreign = sorted(target.text for target in covered - targets)
        if missing:
            checks.append(VerificationCheck.failed("targets", f"The product has no component for {', '.join(missing)}.", GenericVerifier.SOURCE))
        if foreign:
            checks.append(VerificationCheck.failed("targets", f"The product has components for {', '.join(foreign)}, which it was not built for.", GenericVerifier.SOURCE))
        if not missing and not foreign:
            checks.append(VerificationCheck.passed("targets", f"The product serves {', '.join(sorted(target.text for target in targets))}.", GenericVerifier.SOURCE))

        for path in (*(component.path for component in product.components), *product.auxiliary):
            if not path.exists():
                checks.append(VerificationCheck.failed("files", f"The product declares `{Repository.shown(path)}`, which does not exist.", GenericVerifier.SOURCE))
        checks.append(GenericVerifier.shaders(product))
        return VerificationReport(checks=tuple(checks))

    @staticmethod
    def shaders(product: BuildProduct) -> VerificationCheck:
        """The package of an app carries its shader packages of 3D unless the app draws nothing in 3D, since it leaves the 3D renderer out or its `graphics3d.features` of `haylen.json` is an empty list."""
        resolved = product.prepared.product
        if not BuiltInPlugins.draws_3d(resolved.app):
            return VerificationCheck.passed("shaders", "The app leaves 3D out, so its package carries no shader package of 3D.", GenericVerifier.SOURCE)
        if GenericVerifier.MESH_PACKAGE not in resolved.package.files():
            return VerificationCheck.failed(
                "shaders",
                f'The package of the app carries no "{GenericVerifier.MESH_PACKAGE}", the shaders of 3D that it draws with. Build the app again with "haylen app build", which writes them.',
                GenericVerifier.SOURCE,
            )
        return VerificationCheck.passed("shaders", "The package of the app carries its shader packages of 3D.", GenericVerifier.SOURCE)
