from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path
from xml.etree import ElementTree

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
    """The Wear OS app that the `companionApp` contribution of a plugin brings to the build of phones, an application module of the plugin that runs without the engine. The project holds it at `companions/<name>/` as the Gradle project `:companions:<name>`, whose build script takes the application id and the version of the app, the version code of its builds for watches and the keys that sign the app, so Google Play and the watch take it as the watch app of the same app. The watch shows it with the name of the app from `haylen.json` and the launcher icon of the phone app, the one of the template or the one that `platforms.android.files` gives, so the module leaves its own name and icon out. It builds with the app into `<identifier>-companion.apk` of the products, and the bundle formats package its bundle `<identifier>-companion.aab` next to the bundle of the app. The builds of watches and cars carry none: a build for watches is the watch app itself, so a companion stops it, and a car pairs with no watch."""

    FOLDER = "companions"
    SUFFIX = "companion"
    BUILD_SCRIPT = "build.gradle.kts"
    MANIFEST = "src/main/AndroidManifest.xml"
    RESOURCES = "src/main/res"
    # The resources of the launcher icon of the app module, which the watch app takes under the same names.
    ICON = "ic_launcher"
    APP_RESOURCES = f"app/{RESOURCES}"
    ANDROID = "http://schemas.android.com/apk/res/android"
    TOOLS = "http://schemas.android.com/tools"
    # The block that the backend appends to the build script of the module with the identity of the app.
    IDENTITY = AndroidTemplate.FOLDER / "companion.gradle.kts"

    name: str
    owner: str
    module: Path
    identity: str
    label: str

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
        tokens = {"IDENTIFIER": AndroidTemplate.kotlin(app.identifier), "VERSION_CODE": str(AndroidFormFactor.WEAR.version_code(app)), "VERSION_NAME": AndroidTemplate.kotlin(app.version)}
        identity = AndroidTemplate.render(AndroidCompanion.IDENTITY, tokens)
        return AndroidCompanion(str(contribution.field("name")), contribution.owners[0], module, identity, app.name)

    @staticmethod
    def with_modules(product: ResolvedProduct, modules: tuple[tuple[str, Path], ...]) -> tuple[tuple[str, Path], ...]:
        """The Android modules of the plugins with the module of the companion, by the ids of their plugins, whose files of dependency verification join the project."""
        companion = AndroidCompanion.of(product)
        return modules if companion is None else (*modules, (companion.owner, companion.module))

    @property
    def folder(self) -> str:
        return f"{AndroidCompanion.FOLDER}/{self.name}"

    def files(self, icon: Mapping[str, bytes | Path], overrides: dict[str, Path]) -> dict[str, bytes | Path]:
        """The files of the module in the project, with the identity of the app at the end of its build script, the name of the app and its launcher icon in its manifest and the resources of that icon, those of `icon` or else of the template, under the files of the app that `overrides` places in the app module."""
        files: dict[str, bytes | Path] = {}
        for path in sorted(ProductInputs.folder("", self.module).values()):
            relative = path.relative_to(self.module).as_posix()
            # The hashes of the dependencies of the module join the verification metadata of the project instead.
            if relative != AndroidVerification.PLUGIN_FILE:
                files[f"{self.folder}/{relative}"] = path
            if relative.startswith(f"{AndroidCompanion.RESOURCES}/") and path.name.startswith(AndroidCompanion.ICON):
                raise InvalidContributionError(
                    f'The Wear OS module `{Repository.shown(self.module)}` of the plugin "{self.owner}" holds the resource `{relative}`, while the watch app takes the launcher icon of the app. Remove the icon from the module, and give the app its icon with "platforms.android.files" of `haylen.json`.'
                )
        script = (self.module / AndroidCompanion.BUILD_SCRIPT).read_text(encoding="utf-8")
        files[f"{self.folder}/{AndroidCompanion.BUILD_SCRIPT}"] = (script.rstrip("\n") + "\n\n" + self.identity).encode()
        files[f"{self.folder}/{AndroidCompanion.MANIFEST}"] = self.manifest().encode()
        for relative, path in AndroidCompanion.icon(icon, overrides).items():
            files[f"{self.folder}/{AndroidCompanion.RESOURCES}/{relative}"] = path
        return files

    @staticmethod
    def icon(drawn: Mapping[str, bytes | Path], overrides: dict[str, Path]) -> dict[str, bytes | Path]:
        """The resources of the launcher icon of the app module by their paths in the resources, those drawn from the icon of the app or else of the template, and the ones of the app that replace or add to them."""
        resources = AndroidTemplate.PROJECT / AndroidCompanion.APP_RESOURCES
        icon: dict[str, bytes | Path] = {}
        if not drawn:
            icon |= {path.relative_to(resources).as_posix(): path for path in resources.rglob(f"{AndroidCompanion.ICON}*") if path.is_file()}
        for destination, path in (*drawn.items(), *overrides.items()):
            relative = destination.removeprefix(f"{AndroidCompanion.APP_RESOURCES}/")
            if relative != destination and Path(relative).name.startswith(AndroidCompanion.ICON):
                icon[relative] = path
        return dict(sorted(icon.items()))

    def manifest(self) -> str:
        """The manifest of the module with the name of the app and the launcher icon on its application, which fails when the module gives either itself."""
        ElementTree.register_namespace("android", AndroidCompanion.ANDROID)
        ElementTree.register_namespace("tools", AndroidCompanion.TOOLS)
        parser = ElementTree.XMLParser(target=ElementTree.TreeBuilder(insert_comments=True))
        root = ElementTree.fromstring((self.module / AndroidCompanion.MANIFEST).read_text(encoding="utf-8"), parser)
        application = root.find("application")
        if application is None:
            application = ElementTree.SubElement(root, "application")
        for attribute in ("label", "icon"):
            if application.get(f"{{{AndroidCompanion.ANDROID}}}{attribute}") is not None:
                raise InvalidContributionError(
                    f'The manifest of the Wear OS module `{Repository.shown(self.module)}` of the plugin "{self.owner}" gives its application "android:{attribute}", while the watch app takes the name of the app from "name" of `haylen.json` and the launcher icon of the app. Remove the attribute from the manifest of the module.'
                )
        application.set(f"{{{AndroidCompanion.ANDROID}}}label", AndroidTemplate.literal(self.label))
        application.set(f"{{{AndroidCompanion.ANDROID}}}icon", f"@mipmap/{AndroidCompanion.ICON}")
        return ElementTree.tostring(root, encoding="unicode", xml_declaration=True) + "\n"

    @staticmethod
    def apk(products: Path, identifier: str) -> Path:
        return products / f"{identifier}-{AndroidCompanion.SUFFIX}.apk"

    @staticmethod
    def bundle(products: Path, identifier: str) -> Path:
        return products / f"{identifier}-{AndroidCompanion.SUFFIX}.aab"
