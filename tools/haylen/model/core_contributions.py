from types import MappingProxyType

from haylen.model.contribution_type import ContributionType
from haylen.model.merge_mode import MergeMode


class CoreContributions:
    """The contribution type that the core reads itself on every platform, apart from the types of the backends: the oldest system version that a plugin needs, which raises the minimum of the target only where the app allows it."""

    MINIMUM_SYSTEM_VERSION = "minimumSystemVersion"

    @staticmethod
    def minimum_system_version(platforms: frozenset[str]) -> ContributionType:
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["version"],
            "properties": {"version": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$"}},
        }
        return ContributionType(
            CoreContributions.MINIMUM_SYSTEM_VERSION,
            platforms,
            MappingProxyType(schema),
            (),
            MergeMode.ACCUMULATE,
            "The oldest version of the system that the plugin runs on.",
        )
