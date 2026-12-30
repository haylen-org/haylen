from types import MappingProxyType

from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.resolved_project import ResolvedProject


class SystemLibraries:
    """The libraries of Linux that the parts of plugins reach in the system, the contributions `systemLibrary`: what the packages of the app ask the system for and which libraries an app may link."""

    # The field of a `.deb` that names the package of a library, by how much the plugin needs it.
    FIELDS = MappingProxyType({"required": "Depends", "recommended": "Recommends", "suggested": "Suggests"})

    @staticmethod
    def packages(project: ResolvedProject) -> dict[str, tuple[str, ...]]:
        """The packages of Debian by the field of a `.deb` that names them, each once."""
        packages: dict[str, list[str]] = {field: [] for field in SystemLibraries.FIELDS.values()}
        for contribution in project.of_type(CoreContributions.SYSTEM_LIBRARY):
            named = packages[SystemLibraries.FIELDS[SystemLibraries.need(contribution)]]
            package = str(contribution.field("debian"))
            if package not in named:
                named.append(package)
        return {field: tuple(named) for field, named in packages.items()}

    @staticmethod
    def linked(project: ResolvedProject) -> frozenset[str]:
        """The files of the libraries that plugins require, which the binaries of the app may link, since a system without them never starts the app."""
        required = [contribution for contribution in project.of_type(CoreContributions.SYSTEM_LIBRARY) if SystemLibraries.need(contribution) == "required"]
        return frozenset(str(file) for contribution in required for file in contribution.field("files"))

    @staticmethod
    def need(contribution: MergedContribution) -> str:
        return str(contribution.field("need", CoreContributions.SYSTEM_LIBRARY_NEED))
