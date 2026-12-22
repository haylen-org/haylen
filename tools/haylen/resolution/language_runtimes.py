from collections.abc import Iterable

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.app_manifest import AppManifest
from haylen.model.capability import Capability
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution


class LanguageRuntimes:
    """The language runtimes that the plugins of an app declare with `languageRuntime` contributions: the runtime of the kind of an app, whose sources lie in a folder inside `source` of the app, and the suffixes of the sources of every runtime, which a release never ships as text."""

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
    def sources(contributions: Iterable[MergedContribution]) -> dict[str, str]:
        """The suffixes of the sources of every language runtime with the kind of each, which a release never ships as text."""
        return {
            str(extension): str(contribution.field("kind"))
            for contribution in contributions
            if contribution.type == CoreContributions.LANGUAGE_RUNTIME
            for extension in contribution.field("extensions")
        }
