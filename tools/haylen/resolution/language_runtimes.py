from collections.abc import Iterable
from pathlib import PurePosixPath

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.app_manifest import AppManifest
from haylen.model.capability import Capability
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution


class LanguageRuntimes:
    """The language runtimes that the plugins of an app declare with `languageRuntime` contributions: the runtime of the kind of an app, whose sources lie in a folder inside `source` of the app, the suffixes of the sources of every runtime, which a release never ships, and the suffixes of the code that their compilers write in place of the sources, which a release holds as compiled code."""

    @staticmethod
    def of_app(app: AppManifest, contributions: Iterable[MergedContribution]) -> MergedContribution | None:
        """Returns the runtime of the kind of an app, or nothing for a Lua or a C++ app, and fails when no plugin of the app runs its kind or when the entry of the runtime lies outside its folder."""
        if app.runtime is None:
            return None
        declared = [contribution for contribution in contributions if contribution.type == CoreContributions.LANGUAGE_RUNTIME]
        runtime = next((contribution for contribution in declared if contribution.field("kind") == app.runtime), None)
        if runtime is None:
            kinds = ", ".join(f'"{contribution.field("kind")}"' for contribution in declared) or "none"
            raise InvalidManifestError(
                f'The "kind" of `{app.origin}` is "{app.runtime}", which no plugin of the app runs. Add the plugin of the language runtime of the kind to "plugins". The kinds of the runtimes of its plugins are {kinds}.',
                origin=app.origin,
            )
        folder = str(runtime.field("folder")).rstrip("/")
        entry = str(runtime.field("entry"))
        if not entry.startswith(f"{folder}/"):
            owners = " and ".join(f'the plugin "{owner}"' for owner in runtime.owners)
            raise InvalidManifestError(
                f'The language runtime "{app.runtime}" of {owners} starts "{entry}", which lies outside its folder "{folder}". Name an entry inside the folder.', origin=runtime.origins[0]
            )
        return runtime

    @staticmethod
    def check_compiler(runtime: MergedContribution, contributions: Iterable[MergedContribution]) -> None:
        """Fails when the compiler of a runtime is no tool extension of its plugin that compiles every suffix of its sources, or when the suffix of its code is one of those of its sources."""
        name = runtime.field("compiler")
        if name is None:
            return
        kind = runtime.field("kind")
        plugin = runtime.owners[0]
        sources = list(runtime.field("extensions"))
        code = str(runtime.field("code"))
        if code in sources:
            raise InvalidManifestError(
                f'The language runtime "{kind}" of the plugin "{plugin}" names the code "{code}", which is a suffix of its sources too. Name a suffix of its own for the code.',
                origin=runtime.origins[0],
            )
        extension = next(
            (contribution for contribution in contributions if contribution.type == CoreContributions.TOOL_EXTENSION and contribution.field("name") == name and plugin in contribution.owners), None
        )
        if extension is None or "compiler" not in extension.field("kinds"):
            raise InvalidManifestError(
                f'The language runtime "{kind}" of the plugin "{plugin}" names the compiler "{name}", which is no "toolExtension" of the plugin with the kind "compiler". Add the extension to the "contributions" of the plugin.',
                origin=runtime.origins[0],
            )
        missing = [suffix for suffix in sources if suffix not in extension.field("files")]
        if missing:
            listed = ", ".join(f'"{suffix}"' for suffix in missing)
            raise InvalidManifestError(
                f'The compiler "{name}" of the language runtime "{kind}" takes no file {listed} of its sources. Add the suffixes to the "files" of the extension.', origin=runtime.origins[0]
            )

    @staticmethod
    def check_target(app: AppManifest, runtime: MergedContribution, target: str, capabilities: frozenset[Capability]) -> None:
        """Fails when the runtime of an app only compiles its code into machine code as it runs, on a target whose system maps no executable memory, such as iOS."""
        if set(runtime.field("modes")) != {"justInTime"} or Capability.EXECUTABLE_MEMORY in capabilities:
            return
        owners = " and ".join(f'the plugin "{owner}"' for owner in runtime.owners)
        raise UnsupportedTargetError(
            f'The language runtime "{app.runtime}" of {owners} only compiles the code of an app as it runs, which "{target}" does not allow, since its system maps no executable memory. Use a runtime of the kind that compiles ahead of time or interprets.',
            origin=app.origin,
        )

    @staticmethod
    def kind(app: AppManifest, contributions: Iterable[MergedContribution]) -> str | None:
        """The kind of the language runtime of an app, whose package carries `source` of the app, or nothing for a Lua or a C++ app."""
        runtime = LanguageRuntimes.of_app(app, contributions)
        return None if runtime is None else str(runtime.field("kind"))

    @staticmethod
    def entries(runtime: MergedContribution) -> tuple[str, ...]:
        """The files that start an app of a runtime, which the engine looks for in this order: the code that the compiler of the runtime writes for the entry, when the runtime has one, and the entry as the developer writes it."""
        entry = str(runtime.field("entry"))
        code = runtime.field("code")
        if code is None:
            return (entry,)
        return (str(PurePosixPath(entry).with_suffix(str(code))), entry)

    @staticmethod
    def compiled_code(contributions: Iterable[MergedContribution]) -> tuple[str, ...]:
        """The suffixes of the code that the compilers of the language runtimes write, which a protected release holds as compiled code."""
        return tuple(sorted({str(contribution.field("code")) for contribution in contributions if contribution.type == CoreContributions.LANGUAGE_RUNTIME and contribution.field("code") is not None}))

    @staticmethod
    def sources(contributions: Iterable[MergedContribution]) -> dict[str, str]:
        """The suffixes of the sources of every language runtime with the kind of each, which a release never ships as text."""
        return {
            str(extension): str(contribution.field("kind"))
            for contribution in contributions
            if contribution.type == CoreContributions.LANGUAGE_RUNTIME
            for extension in contribution.field("extensions")
        }
