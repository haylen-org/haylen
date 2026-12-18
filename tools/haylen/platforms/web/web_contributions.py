from types import MappingProxyType
from typing import ClassVar

from haylen.model.contribution_type import ContributionType
from haylen.model.merge_mode import MergeMode
from haylen.model.override_section import OverrideSection
from haylen.platforms.web.web_platform import WebPlatform
from haylen.platforms.web.web_project import WebProject


class WebContributions:
    """The contribution type that plugins give the site, the ES module that the page imports, and the section `platforms.web` of `haylen.json`, with their JSON Schemas."""

    PLATFORMS = frozenset({WebPlatform.PLATFORM})
    WEB_MODULE: ClassVar[dict[str, object]] = {
        "type": "object",
        "additionalProperties": False,
        "required": ["path"],
        "properties": {"path": {"type": "string", "minLength": 1, "description": "The ES module of the plugin, relative to the plugin folder, whose folder goes to the site with it."}},
    }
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
    def types() -> MappingProxyType[str, ContributionType]:
        module = ContributionType(
            WebProject.CONTRIBUTION,
            WebContributions.PLATFORMS,
            MappingProxyType(WebContributions.WEB_MODULE),
            (),
            MergeMode.ACCUMULATE,
            "An ES module that the page imports and loads before the app starts.",
        )
        return MappingProxyType({WebProject.CONTRIBUTION: module})

    @staticmethod
    def sections() -> MappingProxyType[str, OverrideSection]:
        section = OverrideSection(
            WebPlatform.PLATFORM, WebContributions.PLATFORMS, MappingProxyType(WebContributions.SECTION), MappingProxyType({}), "The page scripts and the files of the site of the app."
        )
        return MappingProxyType({WebPlatform.PLATFORM: section})
