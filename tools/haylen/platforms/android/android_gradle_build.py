import shutil
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_component import ProductComponent
from haylen.native.elf_file import ElfFile
from haylen.native.symbol_files import SymbolFiles
from haylen.platforms.android.android_apk import AndroidApk
from haylen.platforms.android.android_companion import AndroidCompanion
from haylen.platforms.android.android_native_build import AndroidNativeBuild
from haylen.platforms.android.android_plugin_parts import AndroidPluginParts
from haylen.platforms.android.android_signing_key import AndroidSigningKey
from haylen.platforms.android.android_template import AndroidTemplate
from haylen.platforms.android.android_verification import AndroidVerification
from haylen.toolchains.gradle import Gradle


class AndroidGradleBuild:
    """Builds a prepared Android project with the pinned Gradle, whose outputs, project cache and native build trees go to the build folder of the product. A release whose shards went into install-time asset packs builds the universal APK of the bundle, which holds the asset packs that install with the app as Google Play installs them, and with asset packs that Play delivers after the install also the bundle, which holds them. The products folder receives the APK and the bundle under the identifier of the app, and the APK of the Wear OS app of a companion, which builds with the app, under the identifier followed by `-companion`."""

    # The preparation records the asset packs of the project in its state, by their delivery.
    INSTALL_PACKS = "installTimePacks"
    DELIVERED_PACKS = "deliveredPacks"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def names(prepared: PreparedProject, key: str) -> tuple[str, ...]:
        value = prepared.state.extra.get(key, "")
        return tuple(name for name in value.split(",") if name)

    def gradle(self, prepared: PreparedProject, tasks: list[str]) -> None:
        """Runs tasks of the project with the keys of the app in the environment of Gradle."""
        product = prepared.product
        keys = [AndroidSigningKey.release(product.app.folder, self.context.environment)] if product.configuration is Configuration.RELEASE else []
        debug = AndroidSigningKey.find(product.app.folder, "debug", self.context.environment)
        if debug is not None:
            keys.append(debug)
        environment = dict(self.context.environment)
        for key in keys:
            environment |= key.environment()
        command: list[object] = [Gradle.path(self.context), "-p", prepared.project, *tasks, f"--max-workers={self.context.jobs}", "--project-cache-dir", prepared.folders.build / "gradle-cache"]
        try:
            self.context.process.run(command, env=environment)
        except BuildError as error:
            refused = AndroidVerification.explain(error.details, AndroidCompanion.with_modules(product, AndroidPluginParts.of(product).modules))
            if refused is None:
                raise
            raise refused from error

    def run(self, prepared: PreparedProject) -> BuildProduct:
        product = prepared.product
        variant = product.configuration.value
        packed = bool(AndroidGradleBuild.names(prepared, AndroidGradleBuild.INSTALL_PACKS))
        delivered = bool(AndroidGradleBuild.names(prepared, AndroidGradleBuild.DELIVERED_PACKS))
        tasks = [f":app:package{variant}UniversalApk" if packed else f":app:assemble{variant}"]
        if delivered:
            tasks.append(f":app:bundle{variant}")
        companion = AndroidCompanion.of(product)
        if companion is not None:
            tasks.append(f"{AndroidTemplate.module(companion.folder)}:assemble{variant}")
        self.context.terminal.step(f'Building the Android app with Gradle in the "{variant}" configuration')
        self.gradle(prepared, tasks)

        outputs = AndroidGradleBuild.outputs(prepared)
        built = AndroidGradleBuild.newest(outputs / ("apk_from_bundle" if packed else "apk") / variant.lower(), "*.apk")
        products = prepared.folders.products
        Folders.remove(products)
        products.mkdir(parents=True)
        apk = products / f"{product.app.identifier}.apk"
        shutil.copy2(built, apk)
        if delivered:
            shutil.copy2(AndroidGradleBuild.newest(outputs / "bundle" / variant.lower(), "*.aab"), AndroidGradleBuild.bundle(prepared))
        if companion is not None:
            built_companion = AndroidGradleBuild.newest(AndroidGradleBuild.outputs(prepared, companion.folder) / "apk" / variant.lower(), "*.apk")
            shutil.copy2(built_companion, AndroidCompanion.apk(products, product.app.identifier))

        components = tuple(ProductComponent(target=project.target, path=apk, kind="abi") for project in product.projects)
        symbols = (AndroidGradleBuild.symbols(prepared, AndroidApk(apk)),) if product.configuration is Configuration.RELEASE else ()
        return BuildProduct(prepared=prepared, path=apk, kind="apk", components=components, auxiliary=symbols)

    def bundle_only(self, prepared: PreparedProject) -> Path:
        """Builds the bundle of a project whose build made only its APK, since Google Play delivers none of its asset packs after the install, and returns it."""
        variant = prepared.product.configuration.value
        self.context.terminal.step(f'Building the bundle of the Android app with Gradle in the "{variant}" configuration')
        self.gradle(prepared, [f":app:bundle{variant}"])
        bundle = AndroidGradleBuild.bundle(prepared)
        shutil.copy2(AndroidGradleBuild.newest(AndroidGradleBuild.outputs(prepared) / "bundle" / variant.lower(), "*.aab"), bundle)
        return bundle

    def companion_bundle(self, prepared: PreparedProject, companion: AndroidCompanion) -> Path:
        """Builds the bundle of the Wear OS app of a companion, which Google Play takes next to the bundle of the app, and returns it."""
        variant = prepared.product.configuration.value
        self.context.terminal.step(f'Building the bundle of the Wear OS app "{companion.name}" with Gradle in the "{variant}" configuration')
        self.gradle(prepared, [f"{AndroidTemplate.module(companion.folder)}:bundle{variant}"])
        bundle = AndroidCompanion.bundle(prepared.folders.products, prepared.product.app.identifier)
        shutil.copy2(AndroidGradleBuild.newest(AndroidGradleBuild.outputs(prepared, companion.folder) / "bundle" / variant.lower(), "*.aab"), bundle)
        return bundle

    @staticmethod
    def outputs(prepared: PreparedProject, module: str = "app") -> Path:
        """The outputs of a module of the project, which builds into the folder of its place in the build folder of Gradle."""
        return prepared.folders.build / "gradle" / module / "outputs"

    @staticmethod
    def bundle(prepared: PreparedProject) -> Path:
        return prepared.folders.products / f"{prepared.product.app.identifier}.aab"

    @staticmethod
    def newest(folder: Path, pattern: str) -> Path:
        found = sorted(folder.glob(pattern), key=lambda path: path.stat().st_mtime) if folder.is_dir() else []
        if not found:
            raise BuildError(f'Gradle built no "{pattern}" into `{Repository.shown(folder)}`, although it succeeded. Build the app again with "--verbose" to see the output of Gradle.')
        return found[-1]

    @staticmethod
    def symbols(prepared: PreparedProject, apk: AndroidApk) -> Path:
        """Places the library of the app of a release for each ABI as it links, with its symbol table and the line tables of the app and of the engine, in a folder per ABI of the symbols of the product. The external native build keeps it in the symbols folder of its tree, while Gradle strips the library that it packs. Gradle keeps a tree for every set of settings that the app was built with, so the identity of the library in the APK tells which one it came from."""
        library = f"lib{AndroidNativeBuild.APP_LIBRARY}.so"
        built = sorted((prepared.folders.build / "cxx").glob(f"**/symbols/*/{library}"))
        packed = apk.entries()
        files = {}
        for project in prepared.product.projects:
            abi = project.target.abi
            entry = f"lib/{abi}/{library}"
            identity = ElfFile(apk.read(entry), f'"{entry}" of `{Repository.shown(apk.path)}`').build_id() if entry in packed else None
            found = [path for path in built if abi in path.parts and ElfFile.read(path).build_id() == identity]
            if identity is None or not found:
                raise BuildError(
                    f'The native build of "{abi}" kept no symbols of the "{library}" that the APK holds, although it succeeded. Build the app again with "--verbose" to see the output of Gradle.'
                )
            files[f"{abi}/{library}"] = found[0]
        return SymbolFiles.place(prepared.folders.symbols, files)
