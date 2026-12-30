from pathlib import Path
from types import MappingProxyType
from typing import ClassVar

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.toolchain_identity import ToolchainIdentity
from haylen.model.contribution_type import ContributionType
from haylen.model.core_contributions import CoreContributions
from haylen.model.override_section import OverrideSection
from haylen.model.plugin_part import PluginPart
from haylen.resolution.toolchain_requirements import ToolchainRequirements


class DesktopContributions:
    """The contribution types of the core that the projects of Windows and Linux apply, the URL scheme of the links that open the app the binaries and files that plugins put into the product and the libraries of Linux that they reach in the system, the part of plugins that the desktop backend reads and the sections `platforms.windows` and `platforms.linux` of `haylen.json`, with their JSON Schemas."""

    PLATFORMS = ("windows", "linux")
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
        scheme = CoreContributions.url_scheme(platforms, "the installer of Windows and the desktop entry of Linux register")
        file_type = CoreContributions.file_type(platforms, "the installer and the MSIX package of Windows and the desktop entry and the MIME database of Linux register")
        product = CoreContributions.product_types(platforms, "Windows places beside the executable of the app and Linux in the folder of the app, a library in its folder lib")
        requirement = CoreContributions.toolchain_requirement(platforms, {"clang": "Clang, which builds the apps of Linux", "msvc": "the MSVC toolset, which builds the apps of Windows"})
        library = CoreContributions.system_library()
        return MappingProxyType({scheme.name: scheme, file_type.name: file_type, requirement.name: requirement, library.name: library, **product})

    @staticmethod
    def toolchain(system: str, tree: Path) -> dict[str, ToolchainRequirements.Tool]:
        """The tools of the build that plugins name in their `toolchainRequirement`: the compiler that configured the build tree of the app, Clang on Linux and the MSVC toolset on Windows."""
        identity = ToolchainIdentity.load(tree / CMakeTree.TOOLCHAIN)
        reported = next((version for version in identity.compilers.values() if version), None) if identity is not None else None
        if system == "windows":
            return {"msvc": ToolchainRequirements.Tool("the MSVC toolset", lambda: reported, False, "Update the C++ build tools with the Visual Studio Installer.")}
        return {"clang": ToolchainRequirements.Tool("Clang", lambda: reported, False, "Install a newer Clang with the package manager of this distribution.")}

    @staticmethod
    def parts() -> MappingProxyType[str, frozenset[str]]:
        """The part of plugins that the desktop backend reads, the engine part, whose library the app loads."""
        return MappingProxyType({PluginPart.ENGINE: frozenset(DesktopContributions.PLATFORMS)})

    @staticmethod
    def sections() -> MappingProxyType[str, OverrideSection]:
        sections = {
            name: OverrideSection(
                name=name,
                platforms=frozenset({name}),
                schema=MappingProxyType(DesktopContributions.SECTIONS[name]),
                contribution_keys=MappingProxyType({}),
                description=f"The settings and the files of the {name.capitalize()} project of the app.",
            )
            for name in DesktopContributions.PLATFORMS
        }
        return MappingProxyType(sections)
