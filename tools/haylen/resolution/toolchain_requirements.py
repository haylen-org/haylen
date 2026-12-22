import re
from collections.abc import Callable, Mapping
from dataclasses import dataclass

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.version import Version
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.resolved_project import ResolvedProject


class ToolchainRequirements:
    """Checks the `toolchainRequirement` of the plugins of a project against the tools that build it, which its backend names. A tool that the tooling pins, such as the NDK or Emscripten, builds every app at its pin, so a plugin that needs a newer one needs a newer Haylen, while a tool of the machine, such as Xcode or the JDK, is one that the developer updates."""

    VERSION = re.compile(r"\d+(\.\d+){0,2}")

    @dataclass(frozen=True)
    class Tool:
        """A tool that a backend checks: its name for people, its version, which `version` reads only when a plugin names the tool, whether the tooling pins it, and what the developer does when the tool of the machine is too old or missing."""

        title: str
        version: Callable[[], str | None]
        pinned: bool
        advice: str

    @staticmethod
    def check(project: ResolvedProject, tools: Mapping[str, ToolchainRequirements.Tool]) -> None:
        found: dict[str, str | None] = {}
        for requirement in project.of_type(CoreContributions.TOOLCHAIN_REQUIREMENT):
            name = str(requirement.field("tool"))
            needed = str(requirement.field("version"))
            owners = " and ".join(f'The plugin "{owner}"' if index == 0 else f'the plugin "{owner}"' for index, owner in enumerate(requirement.owners))
            tool = tools.get(name)
            if tool is None:
                raise InvalidManifestError(
                    f'{owners} needs the tool "{name}" for "{project.target.name}", whose apps build without it. Leave "{project.target.system}" out of the platforms of the requirement in {ToolchainRequirements.origins(requirement)}.'
                )
            if name not in found:
                found[name] = ToolchainRequirements.version_in(tool.version())
            version = found[name]
            if version is not None and Version.parse(version) >= Version.parse(needed):
                continue
            if tool.pinned:
                raise InvalidManifestError(
                    f"{owners} needs {tool.title} {needed} or newer, and this version of Haylen builds with {tool.title} {version}. Use a version of the plugin that builds with it, or a newer Haylen."
                )
            has = f"{tool.title} {version}" if version is not None else f"no {tool.title}"
            raise MissingToolchainError(f"{owners} needs {tool.title} {needed} or newer, and this machine has {has}. {tool.advice}")

    @staticmethod
    def origins(requirement: MergedContribution) -> str:
        return " and ".join(f"`{origin}`" for origin in requirement.origins)

    @staticmethod
    def version_in(text: str | None) -> str | None:
        """The first version that the text of a tool names, such as "26.2" of "Xcode 26.2"."""
        if text is None:
            return None
        found = ToolchainRequirements.VERSION.search(text)
        return found.group(0) if found else None
