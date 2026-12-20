from types import MappingProxyType

from haylen.model.contribution_type import ContributionType
from haylen.model.merge_mode import MergeMode


class CoreContributions:
    """The contribution types that the core names, apart from the types of the backends, which take the name of their backend in front: the oldest system version that a plugin needs, which the core reads itself on every platform and which raises the minimum of the target only where the app allows it, and the URL scheme of the links that open the app, which each backend that declares it registers with its system."""

    MINIMUM_SYSTEM_VERSION = "minimumSystemVersion"
    URL_SCHEME = "urlScheme"
    NAMES = frozenset({MINIMUM_SYSTEM_VERSION, URL_SCHEME})

    @staticmethod
    def minimum_system_version(platforms: frozenset[str]) -> ContributionType:
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["version"],
            "properties": {"version": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$"}},
        }
        return ContributionType(
            name=CoreContributions.MINIMUM_SYSTEM_VERSION,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The oldest version of the system that the plugin runs on.",
        )

    @staticmethod
    def url_scheme(platforms: frozenset[str], registration: str) -> ContributionType:
        """The URL scheme of the links that open the app, which a backend declares for its platforms with the way it registers the scheme with the system."""
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["scheme"],
            "properties": {"scheme": {"type": "string", "pattern": "^[A-Za-z][A-Za-z0-9+.-]*$", "description": 'A URL scheme as RFC 3986 spells one, such as "camera-scanner".'}},
        }
        return ContributionType(
            name=CoreContributions.URL_SCHEME,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=("scheme",),
            merge=MergeMode.UNIQUE,
            description=f"A URL scheme whose links open the app, which {registration}.",
        )
