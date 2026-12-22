from dataclasses import dataclass

from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.core.tooling_context import ToolingContext
from haylen.core.version import Version
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target
from haylen.sdk.sdk_builder import SdkBuilder
from haylen.sdk.sdk_catalog import SdkCatalog
from haylen.sdk.sdk_selector import SdkSelector


@dataclass(frozen=True)
class ReleaseSdks:
    """The SDK slices of the Release configuration that the projects of plugins build against, such as the engine part that `haylen plugin package` builds and the tests that `haylen plugin test` builds, from the installed SDKs of the current engine sources, building first the SDK that none of them holds."""

    context: ToolingContext
    registry: BackendRegistry

    def of(self, target: str, requested: tuple[str, ...] | None) -> tuple[tuple[Target, SelectedSdk], ...]:
        """The target and the SDK slice of every architecture, the architectures that the target builds apps for by default unless the command names some, each target with the oldest system version that both the target and its slice run on."""
        description = self.registry.target(target)
        built = description.target.architectures
        names = requested or description.default_architectures
        unknown = [name for name in names if name not in built]
        if unknown:
            raise InvalidOptionError(f'The target "{target}" builds for {SchemaValidator.choices(list(built))}, not for {SchemaValidator.choices(unknown, "and")}.')
        targets = tuple(description.target.of_architecture(name) for name in names)
        selector = self.selector()
        missing = tuple(single.architecture for single in targets if selector.lacks(single, Configuration.RELEASE))
        if missing:
            SdkBuilder(self.context, self.registry).build(
                (target,), Configuration.RELEASE, missing, None, "No installed SDK holds the engine of these sources for the target, so the command builds it once before the project of the plugin."
            )
            selector = self.selector()

        selected = []
        for single in targets:
            sdk = selector.select(single, Configuration.RELEASE, None, ())
            floor = max(Version.parse(single.minimum_system_version), Version.parse(sdk.slice.minimum_system_version))
            selected.append((single.of_architecture(single.architecture, floor.text), sdk))
        return tuple(selected)

    def selector(self) -> SdkSelector:
        return SdkSelector(tuple(SdkCatalog(self.context.environment).manifests()), Repository.engine_revision())
