from types import MappingProxyType
from typing import ClassVar

from haylen.model.override_section import OverrideSection
from haylen.model.plugin_part import PluginPart
from haylen.platforms.web.web_platform import WebPlatform


class WebContributions:
    """The parts of plugins that the web backend reads, the ES module that the page imports and the engine part that the runtime links in, and the section `platforms.web` of `haylen.json`, with their JSON Schemas."""

    PLATFORMS = frozenset({WebPlatform.PLATFORM})
    SECTION: ClassVar[dict[str, object]] = {
        "type": "object",
        "additionalProperties": False,
        "properties": {
            "scripts": {
                "type": "array",
                "items": {"type": "string", "minLength": 1},
                "uniqueItems": True,
                "description": "The page scripts of the app, files of the app folder that load after the loader.",
            }
        },
    }

    @staticmethod
    def parts() -> MappingProxyType[str, frozenset[str]]:
        """The parts of plugins that the web backend reads: the web part, whose ES module the page imports before the app starts, and the engine part, which the runtime of the app links in."""
        return MappingProxyType({PluginPart.WEB: WebContributions.PLATFORMS, PluginPart.ENGINE: WebContributions.PLATFORMS})

    @staticmethod
    def sections() -> MappingProxyType[str, OverrideSection]:
        section = OverrideSection(
            name=WebPlatform.PLATFORM,
            platforms=WebContributions.PLATFORMS,
            schema=MappingProxyType(WebContributions.SECTION),
            contribution_keys=MappingProxyType({}),
            description="The page scripts and the files of the site of the app.",
        )
        return MappingProxyType({WebPlatform.PLATFORM: section})
