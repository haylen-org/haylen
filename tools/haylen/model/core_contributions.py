from collections.abc import Mapping
from types import MappingProxyType
from typing import ClassVar

from haylen.model.contribution_type import ContributionType
from haylen.model.merge_mode import MergeMode


class CoreContributions:
    """The contribution types that the core names, apart from the types of the backends, which take the name of their backend in front: the oldest system version that a plugin needs, which the core reads itself on every platform and which raises the minimum of the target only where the app allows it, the URL scheme of the links that open the app, which each backend that declares it registers with its system, the binaries and files that a plugin puts into the product, which each backend that declares them places where its platform finds them, and the oldest version of a tool of the build that a plugin needs, which each backend checks against the tools that build its apps."""

    MINIMUM_SYSTEM_VERSION = "minimumSystemVersion"
    URL_SCHEME = "urlScheme"
    PRODUCT_LIBRARY = "productLibrary"
    PRODUCT_FILE = "productFile"
    HELPER_EXECUTABLE = "helperExecutable"
    LAUNCHER = "launcher"
    LICENSE = "license"
    TOOLCHAIN_REQUIREMENT = "toolchainRequirement"
    NAMES = frozenset({MINIMUM_SYSTEM_VERSION, URL_SCHEME, PRODUCT_LIBRARY, PRODUCT_FILE, HELPER_EXECUTABLE, LAUNCHER, LICENSE, TOOLCHAIN_REQUIREMENT})
    # A path inside the plugin folder or the product, which never leads outside it.
    RELATIVE: ClassVar[dict[str, object]] = {"type": "string", "minLength": 1, "not": {"pattern": "^/|^[A-Za-z]:|\\\\|(^|/)\\.\\.(/|$)"}}
    NAME: ClassVar[dict[str, object]] = {"type": "string", "pattern": "^[A-Za-z0-9][A-Za-z0-9._+-]*$"}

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

    @staticmethod
    def toolchain_requirement(platforms: frozenset[str], tools: Mapping[str, str]) -> ContributionType:
        """The oldest version of a tool of the build that a plugin needs, where `tools` names each tool that the backend checks with what it is."""
        listed = ", ".join(f'"{name}" for {title}' for name, title in sorted(tools.items()))
        schema = {
            "type": "object",
            "additionalProperties": False,
            "required": ["tool", "version"],
            "properties": {
                "tool": {"enum": sorted(tools), "description": f"The tool: {listed}."},
                "version": {"type": "string", "pattern": "^\\d+(\\.\\d+){0,2}$", "description": 'The oldest version of the tool that the plugin builds with, such as "27.0".'},
            },
        }
        return ContributionType(
            name=CoreContributions.TOOLCHAIN_REQUIREMENT,
            platforms=platforms,
            schema=MappingProxyType(schema),
            identity=(),
            merge=MergeMode.ACCUMULATE,
            description="The oldest version of a tool of the build that the plugin needs, which the preparation checks against the tool that builds the app.",
        )

    @staticmethod
    def binary_fields(description: str) -> dict[str, object]:
        """The fields of a binary that a plugin ships for every architecture of a target, one `file` for every architecture or `files` by the names of the architectures, such as `x86_64` and `arm64-v8a`."""
        return {
            "type": "object",
            "additionalProperties": False,
            "required": ["name"],
            "oneOf": [{"required": ["file"]}, {"required": ["files"]}],
            "properties": {
                "name": {**CoreContributions.NAME, "description": description},
                "file": {**CoreContributions.RELATIVE, "description": "The file for every architecture, a path inside the plugin folder."},
                "files": {
                    "type": "object",
                    "minProperties": 1,
                    "additionalProperties": CoreContributions.RELATIVE,
                    "description": 'The file of each architecture by its name, such as "x86_64" or "arm64-v8a", a path inside the plugin folder.',
                },
            },
        }

    @staticmethod
    def product_types(platforms: frozenset[str], places: str) -> dict[str, ContributionType]:
        """The binaries and files that a plugin puts into the product of the platforms of a backend, which `places` says where the backend places them."""
        library = {**CoreContributions.binary_fields('The name of the file of the library in the product, such as "libvendor.so" or "vendor.dll".')}
        helper = {**CoreContributions.binary_fields('The name of the executable in the product, such as "vendor-helper" or "vendor-helper.exe".')}
        product_file = {
            "type": "object",
            "additionalProperties": False,
            "required": ["file", "destination"],
            "properties": {
                "file": {**CoreContributions.RELATIVE, "description": "The file, a path inside the plugin folder."},
                "destination": {**CoreContributions.RELATIVE, "description": 'Its path inside the folder of the app in the product, such as "vendor/servers.json".'},
            },
        }
        launcher = {
            "type": "object",
            "additionalProperties": False,
            "required": ["executable"],
            "properties": {"executable": {**CoreContributions.NAME, "description": "The name of a helper executable of the plugin, which starts the app."}},
        }
        notice = {
            "type": "object",
            "additionalProperties": False,
            "required": ["name", "file"],
            "properties": {
                "name": {**CoreContributions.NAME, "description": 'The name of the software that the license covers, such as "vendor-sdk".'},
                "file": {**CoreContributions.RELATIVE, "description": "The text of the license, a path inside the plugin folder."},
            },
        }
        kinds = (
            (CoreContributions.PRODUCT_LIBRARY, library, ("name",), MergeMode.UNIQUE, f"A prebuilt library that the product carries, which {places}."),
            (CoreContributions.HELPER_EXECUTABLE, helper, ("name",), MergeMode.UNIQUE, f"A prebuilt executable that the product carries, which {places}."),
            (CoreContributions.PRODUCT_FILE, product_file, ("destination",), MergeMode.UNIQUE, "A file that the product carries at a path of the folder of the app."),
            (CoreContributions.LAUNCHER, launcher, (), MergeMode.EXCLUSIVE, "The helper executable that the packages, the installers and the entries of the system start instead of the app."),
            (CoreContributions.LICENSE, notice, ("name",), MergeMode.UNIQUE, "A license that the notices of the product hold."),
        )
        return {
            name: ContributionType(name=name, platforms=platforms, schema=MappingProxyType(schema), identity=identity, merge=merge, description=description)
            for name, schema, identity, merge, description in kinds
        }
