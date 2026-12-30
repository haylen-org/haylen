from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.repository import Repository
from haylen.model.merged_contribution import MergedContribution
from haylen.model.plugin_list import PluginList
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.model.resolved_product import ResolvedProduct
from haylen.pipeline.product_inputs import ProductInputs
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.platforms.android.android_template import AndroidTemplate
from haylen.resolution.parameter_substitution import ParameterSubstitution


@dataclass(frozen=True)
class AndroidPluginParts:
    """What the plugins of an app bring to its Android project, from their merged contributions: the library module of each plugin, which the project holds at `plugins/<id>/` as the Gradle project `:plugins:<id>` and which reaches the modules of the plugins it depends on through the dependencies that the backend adds to its build script, the Maven repositories of their SDKs, the Gradle plugins that the app module applies, whether the app module desugars the core library of Java, the manifest placeholders, the files they place in the project, the packs that one of them delivers from Google Play and `haylen-plugins.json`, which names the plugins whose classes the runtime loads when the process starts, with the class that the Android part of each one names. The runtime never reads `haylen.json` or a `plugin.json` for them, which a protected release keeps inside its encrypted app domain."""

    PLUGINS_FILE = f"app/src/main/assets/{PluginList.FILE}"
    MODULES = "plugins"
    BUILD_SCRIPT = "build.gradle.kts"
    VERIFICATION = "verification-metadata.xml"

    modules: tuple[tuple[str, Path], ...]
    # The modules of the plugins that each module depends on, by the id of its plugin, in the order of the dependencies of its `plugin.json`.
    module_dependencies: tuple[tuple[str, tuple[str, ...]], ...]
    repositories: tuple[str, ...]
    gradle_plugins: tuple[tuple[str, str], ...]
    desugaring: bool
    placeholders: tuple[tuple[str, str], ...]
    project_files: tuple[tuple[str, Path], ...]
    pack_delivery: MergedContribution | None
    plugins_file: bytes

    @staticmethod
    def of(product: ResolvedProduct) -> AndroidPluginParts:
        project = product.primary
        modules = []
        parts = {}
        for plugin in product.plugins:
            part = plugin.part(PluginPart.ANDROID)
            if part is None:
                continue
            module = plugin.folder / str(part.field("module"))
            for needed in ("build.gradle.kts", "src/main/AndroidManifest.xml"):
                if not (module / needed).is_file():
                    raise InvalidContributionError(
                        f'The Gradle module `{Repository.shown(module)}` of the plugin "{plugin.id}" has no "{needed}". Point "parts.android.module" of `{plugin.manifest.origin}` at an Android library module.',
                        origin=plugin.manifest.origin,
                    )
            modules.append((plugin.id, module))
            plugin_class = part.field("class")
            parts[plugin.id] = {} if plugin_class is None else {"class": plugin_class}

        with_modules = {name for name, _ in modules}
        manifests = {plugin.id: plugin.manifest for plugin in product.plugins}
        module_dependencies = tuple((name, tuple(dependency for dependency in manifests[name].dependencies if dependency in with_modules)) for name, _ in modules)

        packs = project.of_type(AndroidContributions.ASSET_PACKS)
        return AndroidPluginParts(
            modules=tuple(modules),
            module_dependencies=module_dependencies,
            repositories=tuple(str(contribution.field("url")) for contribution in project.of_type(AndroidContributions.MAVEN_REPOSITORY)),
            gradle_plugins=tuple((str(contribution.field("id")), str(contribution.field("version"))) for contribution in project.of_type(AndroidContributions.GRADLE_PLUGIN)),
            desugaring=bool(project.of_type(AndroidContributions.DESUGARING)),
            placeholders=tuple(
                (str(contribution.field("name")), ParameterSubstitution.text(contribution.field("value"))) for contribution in project.of_type(AndroidContributions.MANIFEST_PLACEHOLDER)
            ),
            project_files=AndroidPluginParts.files_of(product),
            pack_delivery=packs[0] if packs else None,
            plugins_file=PluginList.encode(product.plugins, parts),
        )

    @staticmethod
    def files_of(product: ResolvedProduct) -> tuple[tuple[str, Path], ...]:
        """The files that plugins place in the project by their paths there. A source that names a file parameter of its plugin is a file of the app folder, and any other source is a file of the plugin folder."""
        plugins = {plugin.id: plugin for plugin in product.plugins}
        placed = []
        for contribution in product.primary.of_type(AndroidContributions.PROJECT_FILE):
            if contribution.field("file") is None:
                continue
            owner = plugins[contribution.owners[0]]
            folder = product.app.folder if AndroidPluginParts.names_app_file(owner, contribution) else contribution.folders[0]
            source = folder / str(contribution.field("file"))
            if not source.exists():
                raise InvalidContributionError(f"The file `{Repository.shown(source)}` that `{contribution.origins[0]}` places in the Android project does not exist.", origin=contribution.origins[0])
            placed.append((str(contribution.field("destination")), source))
        return tuple(placed)

    @staticmethod
    def names_app_file(plugin: ResolvedPlugin, contribution: MergedContribution) -> bool:
        """Tells whether the source of a file of a plugin is a placeholder of one of its file parameters, by the contribution of its `plugin.json` that gives the same file."""
        for raw in plugin.manifest.contributions:
            if raw.type != AndroidContributions.PROJECT_FILE or ParameterSubstitution.apply(raw.fields, plugin.parameters, plugin.manifest.values) != contribution.fields:
                continue
            whole = PluginManifest.PLACEHOLDER.fullmatch(str(raw.fields.get("file", "")))
            return whole is not None and plugin.manifest.parameters[whole[1]].type == "file"
        return False

    @staticmethod
    def module_path(identifier: str) -> str:
        """The path of the module of a plugin in the Gradle project of the app."""
        return AndroidTemplate.module(f"{AndroidPluginParts.MODULES}/{identifier}")

    @staticmethod
    def build_script(module: Path, dependencies: tuple[str, ...]) -> bytes:
        """The build script of a module whose plugin depends on other plugins with modules: the script of the plugin with the modules of those plugins as `api` dependencies, so its code reaches theirs and the modules that depend on it reach them too."""
        script = (module / AndroidPluginParts.BUILD_SCRIPT).read_text(encoding="utf-8")
        lines = "\n".join(f"    api(project({AndroidTemplate.kotlin(AndroidPluginParts.module_path(dependency))}))" for dependency in dependencies)
        added = f"\n// The modules of the plugins that this plugin depends on, which the Android backend of Haylen adds.\ndependencies {{\n{lines}\n}}\n"
        return (script.rstrip("\n") + "\n" + added).encode()

    def files(self) -> dict[str, bytes | Path]:
        """The files of the project that the plugins bring: their modules, the files they place and the list of the plugins of the runtime."""
        files: dict[str, bytes | Path] = {AndroidPluginParts.PLUGINS_FILE: self.plugins_file}
        dependencies = dict(self.module_dependencies)
        for identifier, module in self.modules:
            for path in sorted(ProductInputs.folder("", module).values()):
                relative = path.relative_to(module).as_posix()
                # The hashes of the dependencies of the module join the verification metadata of the project instead.
                if relative != AndroidPluginParts.VERIFICATION:
                    files[f"{AndroidPluginParts.MODULES}/{identifier}/{relative}"] = path
            if dependencies[identifier]:
                files[f"{AndroidPluginParts.MODULES}/{identifier}/{AndroidPluginParts.BUILD_SCRIPT}"] = AndroidPluginParts.build_script(module, dependencies[identifier])
        for destination, source in self.project_files:
            if source.is_file():
                files[destination] = source
                continue
            for path in sorted(ProductInputs.folder("", source).values()):
                files[f"{destination}/{path.relative_to(source).as_posix()}"] = path
        return files
