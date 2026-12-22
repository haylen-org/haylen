from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.repository import Repository
from haylen.model.core_contributions import CoreContributions
from haylen.model.resolved_product import ResolvedProduct
from haylen.pipeline.product_inputs import ProductInputs
from haylen.platforms.android.android_form_factor import AndroidFormFactor
from haylen.platforms.android.android_template import AndroidTemplate
from haylen.platforms.android.android_verification import AndroidVerification


@dataclass(frozen=True)
class AndroidCompanion:
    """The Wear OS app that the `companionApp` contribution of a plugin brings to the build of phones, an application module of the plugin that runs without the engine. The project holds it at `companions/<name>/` as the Gradle project `:<name>`, whose build script takes the application id, the version and the build of the app and the keys that sign the app, so Google Play and the watch take it as the watch app of the same app. It builds with the app into `<identifier>-companion.apk` of the products, and the bundle formats package its bundle `<identifier>-companion.aab` next to the bundle of the app. The builds of watches and cars carry none: a build for watches is the watch app itself, so a companion stops it, and a car pairs with no watch."""

    FOLDER = "companions"
    SUFFIX = "companion"
    BUILD_SCRIPT = "build.gradle.kts"
    MANIFEST = "src/main/AndroidManifest.xml"
    # The block that the backend appends to the build script of the module with the identity of the app.
    IDENTITY = AndroidTemplate.FOLDER / "companion.gradle.kts"

    name: str
    owner: str
    module: Path
    identity: str

    @staticmethod
    def of(product: ResolvedProduct) -> AndroidCompanion | None:
        """The companion of a build, or none for an app without one and for a build of cars."""
        contributions = product.primary.of_type(CoreContributions.COMPANION_APP)
        if not contributions:
            return None
        contribution = contributions[0]
        form_factor = AndroidFormFactor.of(product)
        if form_factor is AndroidFormFactor.WEAR:
            raise InvalidContributionError(
                f'The plugin "{contribution.owners[0]}" brings a Wear OS app, while the profile "{product.app.profile.name}" builds the app itself for {form_factor.devices}. Build the watch app of the profile or the companion of the plugin, not both.',
                origin=contribution.origins[0],
            )
        if form_factor is AndroidFormFactor.AUTOMOTIVE:
            return None
        module = contribution.folders[0] / str(contribution.field("module"))
        for needed in (AndroidCompanion.BUILD_SCRIPT, AndroidCompanion.MANIFEST):
            if not (module / needed).is_file():
                raise InvalidContributionError(
                    f'The Wear OS module `{Repository.shown(module)}` of the plugin "{contribution.owners[0]}" has no "{needed}". Point "module" of its "companionApp" at an Android application module.',
                    origin=contribution.origins[0],
                )
        app = product.app
        tokens = {"IDENTIFIER": AndroidTemplate.kotlin(app.identifier), "VERSION_CODE": str(app.build), "VERSION_NAME": AndroidTemplate.kotlin(app.version)}
        identity = AndroidTemplate.render(AndroidCompanion.IDENTITY, tokens)
        return AndroidCompanion(str(contribution.field("name")), contribution.owners[0], module, identity)

    @staticmethod
    def with_modules(product: ResolvedProduct, modules: tuple[tuple[str, Path], ...]) -> tuple[tuple[str, Path], ...]:
        """The Android modules of the plugins with the module of the companion, by the ids of their plugins, whose files of dependency verification join the project."""
        companion = AndroidCompanion.of(product)
        return modules if companion is None else (*modules, (companion.owner, companion.module))

    @property
    def folder(self) -> str:
        return f"{AndroidCompanion.FOLDER}/{self.name}"

    def files(self) -> dict[str, bytes | Path]:
        """The files of the module in the project, with the identity of the app at the end of its build script."""
        files: dict[str, bytes | Path] = {}
        for path in sorted(ProductInputs.folder("", self.module).values()):
            relative = path.relative_to(self.module).as_posix()
            # The hashes of the dependencies of the module join the verification metadata of the project instead.
            if relative != AndroidVerification.PLUGIN_FILE:
                files[f"{self.folder}/{relative}"] = path
        script = (self.module / AndroidCompanion.BUILD_SCRIPT).read_text(encoding="utf-8")
        files[f"{self.folder}/{AndroidCompanion.BUILD_SCRIPT}"] = (script.rstrip("\n") + "\n\n" + self.identity).encode()
        return files

    @staticmethod
    def apk(products: Path, identifier: str) -> Path:
        return products / f"{identifier}-{AndroidCompanion.SUFFIX}.apk"

    @staticmethod
    def bundle(products: Path, identifier: str) -> Path:
        return products / f"{identifier}-{AndroidCompanion.SUFFIX}.aab"
