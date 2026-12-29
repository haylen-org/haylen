from collections.abc import Mapping
from types import MappingProxyType
from typing import ClassVar

from haylen.core.frozen import Frozen
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.merge_mode import MergeMode
from haylen.model.override_section import OverrideSection
from haylen.model.plugin_part import PluginPart
from haylen.platforms.web.web_platform import WebPlatform
from haylen.resolution.toolchain_requirements import ToolchainRequirements
from haylen.toolchains.emscripten import Emscripten


class WebContributions:
    """The contribution types that plugins give the site of an app, the parts of plugins that the web backend reads, the ES module that the page imports and the engine part that the runtime links in, and the section `platforms.web` of `haylen.json`, with their JSON Schemas."""

    SCRIPT = "web.script"
    POLICY = "web.policy"
    SERVICE_WORKER = "web.serviceWorker"
    MANIFEST = "web.manifest"
    WELL_KNOWN_FILE = "web.wellKnownFile"
    EDITOR_MODULE = "web.editorModule"
    PLATFORMS = frozenset({WebPlatform.PLATFORM})
    PATH: ClassVar[dict[str, object]] = {"type": "string", "minLength": 1, "not": {"pattern": "^/|(^|/)\\.\\.(/|$)"}, "description": "A path relative to the plugin folder."}
    SOURCES: ClassVar[dict[str, object]] = {"type": "array", "items": {"type": "string", "pattern": "^[^\\s;,]+$"}, "uniqueItems": True}
    POLICY_VALUES: ClassVar[dict[str, object]] = {
        "type": "object",
        "additionalProperties": False,
        "properties": {
            "contentSecurityPolicy": {
                "type": "object",
                "propertyNames": {"pattern": "^[a-z]+(-[a-z]+)*$"},
                "additionalProperties": SOURCES,
                "description": "The sources that each directive of the Content Security Policy of the site adds, such as script-src with https://sdk.example.com.",
            },
            "permissionsPolicy": {
                "type": "object",
                "propertyNames": {"pattern": "^[a-z]+(-[a-z]+)*$"},
                "additionalProperties": {"type": "array", "items": {"type": "string", "pattern": '^(self|\\*|https://[^\\s"]+)$'}, "uniqueItems": True},
                "description": "The origins that each feature of the Permissions-Policy of the site allows, self, * or an https origin, such as camera with self.",
            },
            "crossOriginIsolated": {
                "type": "boolean",
                "description": "Whether the page needs cross-origin isolation, true for a plugin that uses SharedArrayBuffer, and false for one whose scripts or frames come from servers that send no resource policy, which isolation blocks.",
            },
        },
    }
    SECTION: ClassVar[dict[str, object]] = {
        "type": "object",
        "additionalProperties": False,
        "properties": {
            "policy": {**POLICY_VALUES, "description": "The sources, features and isolation that the app adds to the policy of its site."},
            "manifest": {"type": "object", "description": "Keys of the web app manifest of the site, such as icons, which win over the ones of the backend."},
            "takeBrowserKeys": {
                "type": "boolean",
                "description": "Whether the app hears the keys that reload, zoom and inspect a page and that reach the address bar instead of the browser, false by default.",
            },
        },
    }

    @staticmethod
    def values(schema: Mapping[str, object]) -> dict[str, object]:
        return {"type": "object", "additionalProperties": False, "required": ["values"], "properties": {"values": dict(schema)}}

    @staticmethod
    def types() -> Mapping[str, ContributionType]:
        script = {
            "type": "object",
            "additionalProperties": False,
            "properties": {
                "src": {"type": "string", "pattern": '^https://[^\\s"]+$', "description": "The https address of the script."},
                "integrity": {
                    "type": "string",
                    "pattern": "^sha(256|384|512)-[A-Za-z0-9+/]+={0,2}$",
                    "description": "The hash of the script at src, as the integrity attribute of a script element writes it.",
                },
                "file": {**WebContributions.PATH, "description": "A script of the plugin folder, whose hash the tooling writes."},
            },
            "oneOf": [{"required": ["src", "integrity"], "not": {"required": ["file"]}}, {"required": ["file"], "not": {"anyOf": [{"required": ["src"]}, {"required": ["integrity"]}]}}],
        }
        entries = (
            (
                WebContributions.SCRIPT,
                script,
                (),
                MergeMode.ACCUMULATE,
                "A classic script of an SDK that the page loads once for every plugin that names it, before the web modules of the plugins load, from an https address with the hash of its content or from the plugin folder.",
            ),
            (
                WebContributions.POLICY,
                WebContributions.values(WebContributions.POLICY_VALUES),
                (),
                MergeMode.DICTIONARY,
                "The sources of the Content Security Policy, the features of the Permissions-Policy and the cross-origin isolation that the site needs.",
            ),
            (
                WebContributions.SERVICE_WORKER,
                {
                    "type": "object",
                    "additionalProperties": False,
                    "required": ["file"],
                    "properties": {
                        "file": {
                            **WebContributions.PATH,
                            "description": "A classic script of the plugin folder that the one service worker of the site imports, which handles events such as push and notificationclick.",
                        }
                    },
                },
                (),
                MergeMode.ACCUMULATE,
                "A script that the one service worker of the site imports, for push messages, clicks on notifications, background sync and caches.",
            ),
            (
                WebContributions.EDITOR_MODULE,
                {
                    "type": "object",
                    "additionalProperties": False,
                    "required": ["file"],
                    "properties": {
                        "file": {
                            **WebContributions.PATH,
                            "description": "An ES module of the plugin folder whose default export is a class with start(context), which a web editor starts with a context of the editor contract.",
                        }
                    },
                },
                (),
                MergeMode.ACCUMULATE,
                "An ES module that a web editor starts with a context of the editor contract, which adds inspectors, property editors, gizmos, panels and commands for the types of the plugin. The site of an app leaves it out, since only an editor runs it.",
            ),
            (
                WebContributions.MANIFEST,
                WebContributions.values({"type": "object"}),
                (),
                MergeMode.DICTIONARY,
                "Keys of the web app manifest of the site, manifest.webmanifest, such as the icons that installing the page to the home screen needs.",
            ),
            (
                WebContributions.WELL_KNOWN_FILE,
                WebContributions.values({"type": "object", "propertyNames": {"pattern": "^[a-z0-9][a-z0-9.-]*$"}, "additionalProperties": {"type": ["object", "array"]}}),
                (),
                MergeMode.DICTIONARY,
                "JSON files of the folder .well-known of the site by their names, such as apple-app-site-association and assetlinks.json, which associate the domain with the apps of the stores.",
            ),
        )
        types = {
            name: ContributionType(name=name, platforms=WebContributions.PLATFORMS, schema=Frozen.freeze(schema), identity=identity, merge=merge, description=description)
            for name, schema, identity, merge, description in entries
        }
        # A page starts the app itself, so the web takes no helper executable and no launcher.
        product = CoreContributions.product_types(WebContributions.PLATFORMS, "the runtime of the page links in")
        types |= {name: product[name] for name in (CoreContributions.PRODUCT_LIBRARY, CoreContributions.PRODUCT_FILE, CoreContributions.LICENSE)}
        types[CoreContributions.FILE_TYPE] = CoreContributions.file_type(
            WebContributions.PLATFORMS, "joins the file handlers of the web app manifest, which a browser that installed the site opens their files with"
        )
        types[CoreContributions.TOOLCHAIN_REQUIREMENT] = CoreContributions.toolchain_requirement(WebContributions.PLATFORMS, {"emscripten": "Emscripten"})
        return MappingProxyType(types)

    @staticmethod
    def toolchain() -> dict[str, ToolchainRequirements.Tool]:
        """The tools of the build that plugins name in their `toolchainRequirement`: the Emscripten that the tooling pins."""
        return {"emscripten": ToolchainRequirements.Tool("Emscripten", lambda: Emscripten.VERSION, True, "")}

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
            contribution_keys=MappingProxyType({"policy": WebContributions.POLICY, "manifest": WebContributions.MANIFEST}),
            description="The policy, the web app manifest and the files of the site of the app.",
        )
        return MappingProxyType({WebPlatform.PLATFORM: section})
