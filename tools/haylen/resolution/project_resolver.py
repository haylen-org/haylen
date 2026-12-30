import dataclasses
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import PurePosixPath

from haylen.contract.tool_protocol import ToolProtocol
from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.frozen import Frozen
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.core.version import Version
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.app_manifest import AppManifest
from haylen.model.app_target import AppTarget
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.configuration import Configuration
from haylen.model.contribution import Contribution
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.engine_part import EnginePart
from haylen.model.merged_contribution import MergedContribution
from haylen.model.native_library import NativeLibrary
from haylen.model.override_section import OverrideSection
from haylen.model.package_layout import PackageLayout
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_parameter import PluginParameter
from haylen.model.plugin_part import PluginPart
from haylen.model.plugin_reference import PluginReference
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.product_folders import ProductFolders
from haylen.model.product_request import ProductRequest
from haylen.model.resolved_plugin import ResolvedPlugin
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.resolved_project import ResolvedProject
from haylen.model.resolved_value import ResolvedValue
from haylen.model.target import Target
from haylen.resolution.app_package import AppPackage
from haylen.resolution.contribution_merger import ContributionMerger
from haylen.resolution.language_runtimes import LanguageRuntimes
from haylen.resolution.plugin_resolver import PluginResolver
from haylen.resolution.plugin_settings import PluginSettings
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.static_linking import StaticLinking
from haylen.sdk.sdk_selector import SdkSelector


@dataclass(frozen=True)
class ProjectResolver:
    """Turns a request into a resolved product in one pipeline, before any backend runs: it picks the target from the descriptions of the registry, resolves the plugins for its platform, merges the contributions of the app and the plugins, settles the oldest system version, chooses the SDK slice of every architecture and freezes the result. The core never names a platform, so a new backend joins without a change here."""

    # The keys that the core reads in every section of `platforms`, apart from the settings that the backend of the section reads.
    CORE_KEYS = ("minimumSystemVersion", "architectures", "files", "afterPrepare")
    # The keys that belong to one platform, so only the section named after a platform takes them.
    PLATFORM_KEYS = ("minimumSystemVersion", "architectures")

    registry: BackendRegistry
    plugins: PluginResolver
    sdks: SdkSelector
    # The environment of the command, which holds the secret parameters that reach the engine parts of the plugins.
    environment: Mapping[str, str]

    # The contribution types that the tooling reads itself on every platform, whatever the backend of the build declares.
    TOOLING_TYPES = frozenset(
        {
            CoreContributions.MINIMUM_SYSTEM_VERSION,
            CoreContributions.TOOL_EXTENSION,
            CoreContributions.PACKAGE_FORMATS,
            CoreContributions.LANGUAGE_RUNTIME,
            CoreContributions.ASSET_FORMAT,
            CoreContributions.SYSTEM_ROLE,
        }
    )
    # Why a Release build needs the identifier that `haylen.json` names.
    RELEASE_IDENTIFIER = "A Release build ships the protected release of the app, whose content keys are kept per identifier"

    def resolve(self, request: ProductRequest) -> ResolvedProduct:
        app = self.plugins.app
        if request.configuration is Configuration.RELEASE:
            app.require_identifier(ProjectResolver.RELEASE_IDENTIFIER)
        entry = self.registry.entry(request.target)
        description = self.registry.target(request.target)
        if app.kind not in description.kinds:
            raise UnsupportedTargetError(f'The target "{description.name}" does not build apps of the kind "{app.kind_name}", and `{app.origin}` describes one.', origin=app.origin)
        sections = self.sections(app, description.platform)
        ProjectResolver.check_platforms(app, frozenset(known.platform for known in self.registry.targets()))
        entry.backend.check_app(app, description.name)
        targets = ProjectResolver.targets(description, request, app)
        loaded = self.plugins.load(request.configuration)
        app = PluginResolver.packaged(app, loaded)
        PluginSettings.check(app, (manifest for _, manifest in loaded))
        ProjectResolver.check_plugin_parts(loaded, self.registry.plugin_parts())
        types = ProjectResolver.contribution_types(self.registry, description.platform)
        resolved = self.plugins.for_platform(loaded, description.platform, types, entry.description.plugin_parts)
        overrides = ProjectResolver.override_contributions(app, sections, self.registry.override_sections(), description.platform)
        merged = ContributionMerger(types).merge((*resolved.contributions, *overrides))
        # Every backend of the platform checks the contributions, and the build takes only those of its own backend and the types that the tooling reads itself.
        delivered = {*entry.description.contribution_types, *ProjectResolver.TOOLING_TYPES}
        if description.platform in entry.description.development_environment:
            delivered.add(CoreContributions.DEVELOPMENT_ENVIRONMENT)
        contributions = tuple(contribution for contribution in merged if contribution.type in delivered)
        runtime = LanguageRuntimes.of_app(app, contributions)
        if runtime is not None:
            LanguageRuntimes.check_compiler(runtime, contributions)
        minimum = ProjectResolver.minimum_system_version(app, sections, resolved.contributions, description.platform)
        graphics = tuple(app.section("window").get("graphicsApis", ()))
        native = ProjectResolver.native_libraries(app, resolved.plugins, description.platform)
        prebuilt = self.prebuilt_engine_parts(resolved.plugins)
        architectures = ProjectResolver.architectures(description, request, app)
        profile = f"-{app.profile.name}" if app.profile is not None else ""
        identity = f"{description.name}{profile}-{request.configuration.value.lower()}"
        if tuple(architectures) != description.default_architectures:
            identity += "-" + "-".join(architectures)
        if request.spare:
            identity += "-spare"
        folders = ProductFolders.of(app.folder, identity)
        kind = None if runtime is None else str(runtime.field("kind"))
        package = PackageLayout.of_app(
            app,
            *PackageLayout.plugin_files(app, (plugin.manifest for plugin in resolved.plugins)),
            folders.shaders,
            folders.processed,
            ProjectResolver.converted(merged),
            kind,
            description.platform,
            AppPackage.loaded_files(merged),
        )
        if description.metal_library is not None:
            package = dataclasses.replace(package, device_shaders=folders.device_shaders)
        permissions = Frozen.freeze({permission: plugin.id for plugin in resolved.plugins for permission in plugin.manifest.permissions})
        settings, defaulted = ProjectResolver.settings(sections, self.registry.override_sections(), description.platform)

        projects = []
        for target in targets:
            floor = str(minimum.value) if minimum.value is not None else None
            sdk = self.sdks.select(target, request.engine_configuration, floor, graphics)
            effective = minimum
            if minimum.value is None or Version.parse(sdk.slice.minimum_system_version) > Version.parse(str(minimum.value)):
                effective = ResolvedValue(sdk.slice.minimum_system_version, f"the SDK `{Repository.shown(sdk.manifest.folder)}`", "The SDK runs on no older system.")
            missing = sorted(description.requires - sdk.slice.capabilities)
            if missing:
                raise UnsupportedTargetError(f'The SDK of "{description.name}" lacks the capabilities {SchemaValidator.choices(missing, "and")} that its backend needs.')
            StaticLinking.check(native, description.platform, description.name, sdk.slice.capabilities)
            if runtime is not None:
                LanguageRuntimes.check_target(app, runtime, description.name, sdk.slice.capabilities)
            built = target.of_architecture(target.architecture, str(effective.value))
            projects.append(
                ResolvedProject(
                    app=app,
                    package=package,
                    target=built,
                    platform=description.platform,
                    engine_configuration=request.engine_configuration,
                    sdk=sdk,
                    plugins=resolved.plugins,
                    contributions=contributions,
                    conditions=resolved.conditions,
                    settings=settings,
                    defaulted_settings=defaulted,
                    native_libraries=native,
                    engine_parts=ProjectResolver.engine_parts(app, resolved.plugins, prebuilt, built, self.environment),
                    built_in_plugins=BuiltInPlugins.kept(app),
                    permissions=permissions,
                    minimum_system_version=effective,
                )
            )

        for project in projects:
            ProductContributions.check(project)
        return ResolvedProduct(request, entry.description.name, identity, tuple(projects), None, None)

    @staticmethod
    def architectures(description: AppTarget, request: ProductRequest, app: AppManifest) -> tuple[str, ...]:
        """Returns the architectures that a request builds: the ones it names, or else the `architectures` of the section of the platform in `haylen.json`, or else the default architectures of the target. A request that names an architecture that the app leaves out fails with both owners."""
        named = app.platforms.get(description.platform, {}).get("architectures")
        built = description.target.architectures
        if named is None:
            return tuple(request.architectures or description.default_architectures)
        key = f"platforms.{description.platform}.architectures"
        unknown = [architecture for architecture in named if architecture not in built]
        if unknown:
            raise InvalidManifestError(
                f'The key "{key}" of `{app.origin}` names {SchemaValidator.choices(unknown, "and")}, while "{description.name}" builds for {SchemaValidator.choices(list(built))}.',
                origin=app.origin,
            )
        left_out = [architecture for architecture in request.architectures or () if architecture not in named]
        if left_out:
            raise UnsupportedTargetError(
                f'The option "--architecture" names {SchemaValidator.choices(left_out, "and")}, which "{key}" of `{app.origin}` leaves out. Add it to the key, or name one of {SchemaValidator.choices(list(named))}.',
                origin=app.origin,
            )
        return tuple(request.architectures or named)

    @staticmethod
    def targets(description: AppTarget, request: ProductRequest, app: AppManifest) -> tuple[Target, ...]:
        """Returns the target of each architecture that the request builds, and fails on an architecture that the target does not build for."""
        architectures = ProjectResolver.architectures(description, request, app)
        built = description.target.architectures
        unknown = [architecture for architecture in architectures if architecture not in built]
        if unknown:
            raise UnsupportedTargetError(f'The target "{description.name}" builds for {SchemaValidator.choices(list(built))}, not for {SchemaValidator.choices(unknown, "and")}.')
        return tuple(description.target.of_architecture(architecture) for architecture in architectures)

    @staticmethod
    def converted(contributions: tuple[MergedContribution, ...]) -> frozenset[str]:
        """The suffixes of the files that the importers and compilers of the tool extensions of the plugins convert, which the package carries converted."""
        suffixes: set[str] = set()
        for contribution in contributions:
            if contribution.type == CoreContributions.TOOL_EXTENSION and {"importer", "compiler"} & set(contribution.field("kinds")):
                suffixes.update(contribution.field("files"))
        return frozenset(suffixes)

    @staticmethod
    def contribution_types(registry: BackendRegistry, platform: str) -> Mapping[str, ContributionType]:
        """Returns the contribution types that plugins may give for a platform: the ones its backends declare and the types that the tooling reads itself on every platform, the oldest system version, the tool extensions, the package formats, the language runtimes, the files that plugins load at run time and the roles of the system, and the development environment where a backend starts the Debug runs of the platform with it."""
        platforms = frozenset({platform})
        types = dict(registry.contribution_types(platform))
        types[CoreContributions.MINIMUM_SYSTEM_VERSION] = CoreContributions.minimum_system_version(platforms)
        types[CoreContributions.TOOL_EXTENSION] = CoreContributions.tool_extension(platforms, ToolProtocol.engine().kinds)
        types[CoreContributions.PACKAGE_FORMATS] = CoreContributions.package_formats(platforms)
        types[CoreContributions.LANGUAGE_RUNTIME] = CoreContributions.language_runtime(platforms)
        types[CoreContributions.ASSET_FORMAT] = CoreContributions.asset_format(platforms)
        types[CoreContributions.SYSTEM_ROLE] = CoreContributions.system_role(platforms)
        if platform in registry.development_environment():
            types[CoreContributions.DEVELOPMENT_ENVIRONMENT] = CoreContributions.development_environment(platforms)
        return types

    def sections(self, app: AppManifest, platform: str) -> dict[str, Mapping[str, object]]:
        """Checks every section of `platforms` against the backend that reads it and returns the sections that apply to a platform."""
        known = self.registry.override_sections()
        problems: list[str] = []
        applying: dict[str, Mapping[str, object]] = {}
        for name, section in app.platforms.items():
            override = known.get(name)
            if override is None:
                names = SchemaValidator.choices(sorted(known)) if known else "none"
                problems.append(f'The section "platforms.{name}" is read by no installed backend. The sections are {names}.')
                continue
            keys = {key: value for key, value in Frozen.thaw(section).items() if key not in ProjectResolver.CORE_KEYS}
            section = {**section, **EnvironmentValues.typed(keys, SchemaValidator(override.schema))}
            if platform in override.platforms:
                problems += app.values.problems(section, ("platforms", name))
                applying[name] = section
            problems += ProjectResolver.section_problems(app, name, section, override, known)
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The file `{app.origin}` has these problems:\n{lines}", origin=app.origin)
        return applying

    @staticmethod
    def section_problems(app: AppManifest, name: str, section: Mapping[str, object], override: OverrideSection, known: Mapping[str, OverrideSection]) -> list[str]:
        problems: list[str] = []
        own = {key: value for key, value in section.items() if key not in ProjectResolver.CORE_KEYS}
        for problem in SchemaValidator(override.schema).problems(Frozen.thaw(own), EnvironmentValues.Pending):
            problems.append(f'In "platforms.{name}": {problem}')

        minimum = section.get("minimumSystemVersion")
        if minimum is not None and not (isinstance(minimum, str) and Version.is_valid(minimum)):
            problems.append(f'The key "platforms.{name}.minimumSystemVersion" must be a version such as "16.3".')
        architectures = section.get("architectures")
        listed = isinstance(architectures, list | tuple) and len(architectures) > 0 and all(isinstance(item, str) for item in architectures)
        if architectures is not None and not (listed and len(set(architectures)) == len(architectures)):
            problems.append(f'The key "platforms.{name}.architectures" must list one or more architectures of the platform, each once, such as ["arm64-v8a"].')
        # The oldest system version and the architectures belong to one platform, so only the section named after a platform takes them.
        for key in ProjectResolver.PLATFORM_KEYS:
            if key in section and name not in override.platforms:
                takers = [f"platforms.{platform}" for platform in sorted(override.platforms) if platform in known]
                sections = f"The sections {SchemaValidator.choices(takers, 'and')} take it." if takers else "No section of its platforms takes it."
                problems.append(f'The section "platforms.{name}" is named after no platform, so it takes no "{key}", which belongs to one platform. {sections}')
        script = section.get("afterPrepare")
        if script is not None and not (isinstance(script, str) and script.endswith(".py") and (app.folder / script).is_file()):
            problems.append(f'The key "platforms.{name}.afterPrepare" must name a Python script of the app folder that exists, such as "native/after-prepare.py".')
        files = section.get("files", {})
        if not isinstance(files, Mapping):
            problems.append(f'The key "platforms.{name}.files" must map paths of the generated project to files or folders of the app.')
            return problems
        for destination, source in files.items():
            path = PurePosixPath(destination)
            if path.is_absolute() or ".." in path.parts or not isinstance(source, str) or not (app.folder / source).exists():
                problems.append(f'The key "platforms.{name}.files.{destination}" must map a path inside the generated project to a file or folder of the app folder that exists.')
        return problems

    @staticmethod
    def settings(sections: Mapping[str, Mapping[str, object]], known: Mapping[str, OverrideSection], platform: str) -> tuple[Mapping[str, Mapping[str, object]], Mapping[str, frozenset[str]]]:
        """Returns the settings of every section that applies to a platform, the ones of the app over the defaults of the backend, with the keys of each section that come from its defaults."""
        settings: dict[str, dict[str, object]] = {}
        defaulted: dict[str, frozenset[str]] = {}
        for name, override in known.items():
            if platform not in override.platforms:
                continue
            given = {key: value for key, value in sections.get(name, {}).items() if key != "minimumSystemVersion"}
            defaults = {key: value for key, value in override.defaults.items() if key not in given}
            if name in sections or defaults:
                settings[name] = {**defaults, **given}
            if defaults:
                defaulted[name] = frozenset(defaults)
        return Frozen.freeze(settings), Frozen.freeze(defaulted)

    @staticmethod
    def override_contributions(app: AppManifest, sections: Mapping[str, Mapping[str, object]], known: Mapping[str, OverrideSection], platform: str) -> tuple[Contribution, ...]:
        """Turns the keys of the sections that are contributions of the app into contributions owned by `app`, which merge with those of the plugins."""
        contributions = []
        for name, section in sections.items():
            for key, kind in known[name].contribution_keys.items():
                if key in section:
                    origin = f"{app.origin} at platforms.{name}.{key}"
                    contributions.append(Contribution(kind, (platform,), Frozen.freeze({"values": section[key]}), "app", origin, app.folder, None))
        return tuple(contributions)

    @staticmethod
    def minimum_system_version(app: AppManifest, sections: Mapping[str, Mapping[str, object]], contributions: tuple[Contribution, ...], platform: str) -> ResolvedValue:
        """Settles the oldest system version of a platform. A version of the app is final, and a plugin that needs a newer one fails the resolution instead of moving the audience of the app, while without one the newest version that a plugin needs counts."""
        requirements = [(Version.parse(str(item.fields["version"])), item) for item in contributions if item.type == CoreContributions.MINIMUM_SYSTEM_VERSION]
        own = sections.get(platform, {}).get("minimumSystemVersion")
        if own is not None:
            version = Version.parse(str(own))
            higher = [item for needed, item in requirements if needed > version]
            if higher:
                needs = [f'the plugin "{item.owner}" needs {item.fields["version"]}' for item in higher]
                joined = needs[0] if len(needs) == 1 else f"{', '.join(needs[:-1])} and {needs[-1]}"
                raise UnsupportedTargetError(
                    f'The app runs on "{platform}" {own} and newer, as "platforms.{platform}.minimumSystemVersion" of `{app.origin}` says, while {joined}. Raise the version of the app, or remove the plugin.',
                    origin=app.origin,
                )
            return ResolvedValue(str(own), f'{app.origin} at "platforms.{platform}.minimumSystemVersion"', "The app sets it.")
        if not requirements:
            return ResolvedValue(None, "the SDK", "Neither the app nor a plugin sets it.")
        version, item = max(requirements, key=lambda requirement: requirement[0])
        return ResolvedValue(str(item.fields["version"]), item.origin, f'The plugin "{item.owner}" needs it, and the app sets none.')

    @staticmethod
    def check_platforms(app: AppManifest, platforms: frozenset[str]) -> None:
        """Fails on a native library or a texture profile of the app that names a platform for which no installed backend builds apps, so a misspelled platform never leaves the library out of an app or its textures in other formats."""
        named = [(f'The native library "{library.name}"', {*library.platforms, *library.files}) for library in app.native]
        named += [(f'The key "textures.profiles.{name}.formats"', set(profile.get("formats", ()))) for name, profile in app.section("textures").get("profiles", {}).items()]
        for owner, given in named:
            unknown = sorted(given - platforms)
            if unknown:
                raise InvalidManifestError(
                    f"{owner} of `{app.origin}` names {SchemaValidator.choices(unknown, 'and')}, for which no installed backend builds apps. The platforms are {SchemaValidator.choices(sorted(platforms), 'and')}.",
                    origin=app.origin,
                )

    @staticmethod
    def check_plugin_parts(loaded: tuple[tuple[PluginReference, PluginManifest], ...], reads: Mapping[str, frozenset[str]]) -> None:
        """Fails on a part of a plugin that names a platform where no installed backend reads that part, so a misspelled platform never leaves the part out of an app."""
        problems = []
        for _, manifest in loaded:
            for part in manifest.parts.values():
                unread = sorted(set(part.platforms or ()) - reads.get(part.name, frozenset()))
                if part.native and unread:
                    read = SchemaValidator.choices(sorted(reads.get(part.name, frozenset())), "and") if reads.get(part.name) else "no platform"
                    problems.append(f'The part "{part.name}" of `{manifest.origin}` names {SchemaValidator.choices(unread, "and")}, where no installed backend reads it. Backends read it on {read}.')
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The plugins of the app have these problems:\n{lines}")

    @staticmethod
    def native_libraries(app: AppManifest, plugins: tuple[ResolvedPlugin, ...], platform: str) -> tuple[NativeLibrary, ...]:
        """Returns the native libraries of the app and of its plugins that ship to a platform, which Lua loads by their names, so no two of them share a name."""
        libraries = [library for library in app.native if library.ships_to(platform)]
        for plugin in plugins:
            for library in plugin.manifest.native:
                if not library.ships_to(platform):
                    continue
                if any(known.name == library.name for known in libraries):
                    raise InvalidManifestError(
                        f'The plugin "{plugin.id}" adds the native library "{library.name}", which the app or another plugin adds too. Rename one of them.', origin=plugin.manifest.origin
                    )
                libraries.append(library)
        return tuple(libraries)

    def prebuilt_engine_parts(self, plugins: tuple[ResolvedPlugin, ...]) -> dict[str, PrebuiltEnginePart]:
        """Reads the prebuilt binaries of the engine parts that name them, by plugin, and refuses binaries that another plugin or another version of the plugin contract built, since the entry of a binary reaches only the tables of the version it was built for."""
        prebuilt = {}
        for plugin in plugins:
            part = plugin.part(PluginPart.ENGINE)
            if part is None or part.field("prebuilt") is None:
                continue
            binaries = PrebuiltEnginePart.load(plugin.folder / str(part.field("prebuilt")))
            if (binaries.id, binaries.entries) != (plugin.id, plugin.manifest.engine_entries):
                raise InvalidManifestError(
                    f'The prebuilt engine part `{binaries.origin}` belongs to the plugin "{binaries.id}", and the plugin "{plugin.id}" names it. Package the engine part of "{plugin.id}" with "haylen plugin package".',
                    origin=plugin.manifest.origin,
                )
            if binaries.contract != self.plugins.contract:
                raise InvalidManifestError(
                    f'The prebuilt engine part of the plugin "{plugin.id}" was built for version {binaries.contract} of the plugin contract, and this Haylen has version {self.plugins.contract}. Package it again with the SDK of this Haylen, or take a version of the plugin built for it.',
                    origin=binaries.origin,
                )
            prebuilt[plugin.id] = binaries
        return prebuilt

    @staticmethod
    def engine_parts(app: AppManifest, plugins: tuple[ResolvedPlugin, ...], prebuilt: Mapping[str, PrebuiltEnginePart], target: Target, environment: Mapping[str, str]) -> tuple[EnginePart, ...]:
        """Returns the engine parts of the plugins that apply to the target of one architecture, in load order, which the app links and hands the engine, each prebuilt one with its slices of the target after their files were checked, and each part with a plugin of the process scope with the services that the `choose` of the `engine` section of `haylen.json` gives that plugin, since the plugins of the process start before the engine reads `haylen.json`, and each part with the values of the parameters of its plugin and the secrets that reach it, whose absence fails only the build that writes them."""
        choices = {str(service): str(chosen) for service, chosen in app.section("engine").get("choose", {}).items()}
        parts = []
        for plugin in plugins:
            part = plugin.part(PluginPart.ENGINE)
            if part is None:
                continue
            entry = part.field("entry")
            process = part.field("processEntry")
            chooses = tuple(service for service, chosen in choices.items() if chosen == plugin.id) if process is not None else ()
            entries = (None if entry is None else str(entry), None if process is None else str(process))
            secrets = tuple(ProjectResolver.engine_secret(plugin, parameter, environment) for parameter in plugin.manifest.parameters.values() if parameter.secret and parameter.engine)
            binaries = prebuilt.get(plugin.id)
            if binaries is None:
                parts.append(EnginePart(plugin.id, *entries, plugin.folder / str(part.field("cmake")), None, (), chooses, plugin.parameters, secrets))
                continue
            slices = ProjectResolver.prebuilt_slices(binaries, target)
            parts.append(EnginePart(plugin.id, *entries, None, binaries, slices, chooses, plugin.parameters, secrets))
        return tuple(parts)

    @staticmethod
    def engine_secret(plugin: ResolvedPlugin, parameter: PluginParameter, environment: Mapping[str, str]) -> EnginePart.Secret:
        """The secret parameter of a plugin as its engine part takes it, with the variable that `haylen.json` or the default of the parameter names."""
        variable = EnvironmentValues.whole(parameter.given(plugin.reference.parameters))
        value = environment.get(variable) or None if variable is not None else None
        return EnginePart.Secret(parameter.name, variable, value, not parameter.required and parameter.name not in plugin.reference.parameters)

    @staticmethod
    def prebuilt_slices(binaries: PrebuiltEnginePart, target: Target) -> tuple[PrebuiltEnginePart.Slice, ...]:
        """The slices of prebuilt binaries that serve a target, failing when none does or one needs a newer system than the app runs on."""
        slices = tuple(candidate for candidate in binaries.slices if candidate.serves(target))
        if not slices:
            held = SchemaValidator.choices(sorted({candidate.text for candidate in binaries.slices}), "and") if binaries.slices else "none"
            raise UnsupportedTargetError(
                f'The prebuilt engine part of the plugin "{binaries.id}" has no binary for "{target.text}", and it holds {held}. Package it for that target with "haylen plugin package".',
                origin=binaries.origin,
            )
        for candidate in slices:
            if Version.parse(candidate.minimum_system_version) > Version.parse(target.minimum_system_version):
                raise UnsupportedTargetError(
                    f'The prebuilt engine part of the plugin "{binaries.id}" runs on "{target.system}" {candidate.minimum_system_version} or newer, and the app runs on {target.minimum_system_version}. Raise the oldest system version of the app, or package the plugin for {target.minimum_system_version}.',
                    origin=binaries.origin,
                )
            binaries.check(candidate)
        return slices
