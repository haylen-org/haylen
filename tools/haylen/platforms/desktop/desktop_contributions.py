from types import MappingProxyType
from typing import ClassVar

from haylen.model.contribution_type import ContributionType
from haylen.model.merge_mode import MergeMode
from haylen.model.override_section import OverrideSection
from haylen.model.plugin_part import PluginPart
from haylen.platforms.desktop.desktop_links import DesktopLinks


class DesktopContributions:
    """The contribution type that plugins give the projects of Windows and Linux, the URL scheme of the links that open the app, the part of plugins that the desktop backend reads and the sections `platforms.windows` and `platforms.linux` of `haylen.json`, with their JSON Schemas."""

    PLATFORMS = ("windows", "linux")
    URL_SCHEME: ClassVar[dict[str, object]] = {
        "type": "object",
        "additionalProperties": False,
        "required": ["scheme"],
        "properties": {"scheme": {"type": "string", "pattern": "^[A-Za-z][A-Za-z0-9+.-]*$", "description": 'A URL scheme as RFC 3986 spells one, such as "camera-scanner".'}},
    }
    EXECUTABLE_NAME: ClassVar[dict[str, str]] = {
        "type": "string",
        "pattern": "^[a-z0-9][a-z0-9-]*$",
        "description": "The name of the executable and of the packages of the app in lowercase dash-case, the name of the app folder in lowercase dash-case by default.",
    }
    # The settings of each desktop, besides the keys that the core reads.
    SECTIONS: ClassVar[dict[str, object]] = {
        "windows": {
            "type": "object",
            "additionalProperties": False,
            "properties": {
                "executableName": EXECUTABLE_NAME,
                "console": {"type": "boolean", "default": False, "description": "Whether the app runs in the console subsystem with a console of its own, false by default."},
                "executionLevel": {
                    "enum": ["asInvoker", "highestAvailable", "requireAdministrator"],
                    "default": "asInvoker",
                    "description": 'The rights that the app asks Windows for when it starts, "asInvoker" by default, "highestAvailable" or "requireAdministrator", which shows the prompt of User Account Control.',
                },
            },
        },
        "linux": {"type": "object", "additionalProperties": False, "properties": {"executableName": EXECUTABLE_NAME}},
    }

    @staticmethod
    def types() -> MappingProxyType[str, ContributionType]:
        platforms = frozenset(DesktopContributions.PLATFORMS)
        scheme = ContributionType(
            DesktopLinks.CONTRIBUTION,
            platforms,
            MappingProxyType(DesktopContributions.URL_SCHEME),
            ("scheme",),
            MergeMode.UNIQUE,
            "A URL scheme whose links open the app, which the installer of Windows and the desktop entry of Linux register.",
        )
        return MappingProxyType({DesktopLinks.CONTRIBUTION: scheme})

    @staticmethod
    def parts() -> MappingProxyType[str, frozenset[str]]:
        """The part of plugins that the desktop backend reads, the engine part, whose library the app loads."""
        return MappingProxyType({PluginPart.ENGINE: frozenset(DesktopContributions.PLATFORMS)})

    @staticmethod
    def sections() -> MappingProxyType[str, OverrideSection]:
        sections = {
            name: OverrideSection(
                name, frozenset({name}), MappingProxyType(DesktopContributions.SECTIONS[name]), MappingProxyType({}), f"The settings and the files of the {name.capitalize()} project of the app."
            )
            for name in DesktopContributions.PLATFORMS
        }
        return MappingProxyType(sections)
