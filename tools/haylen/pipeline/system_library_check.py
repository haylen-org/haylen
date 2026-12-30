from collections.abc import Collection
from pathlib import Path

from haylen.core.repository import Repository
from haylen.model.core_contributions import CoreContributions
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_project import ResolvedProject
from haylen.model.verification_check import VerificationCheck
from haylen.native.c_library_check import CLibraryCheck
from haylen.native.elf_file import ElfFile
from haylen.resolution.product_contributions import ProductContributions
from haylen.resolution.system_libraries import SystemLibraries


class SystemLibraryCheck:
    """The check that a Linux app starts on a system that holds no library beyond the ones that every app builds against: each library that its executables and its libraries link ships with the app, belongs to the sysroot of Linux or is one that a plugin requires of the system."""

    @staticmethod
    def verify(project: ResolvedProject, folder: Path, sysroot: Collection[str], source: str) -> VerificationCheck:
        """Checks every executable and library in the folder of an app against the libraries of the sysroot."""
        files = [path for path in sorted(folder.rglob("*")) if CLibraryCheck.is_elf(path)]
        held = {*sysroot, *(path.name for path in files), *SystemLibraries.linked(project)}
        lacking = {path: sorted(ElfFile.read(path).needed_libraries() - held) for path in files}
        links = [f"`{Repository.shown(path)}`{SystemLibraryCheck.origin(project, path.name)} links {SystemLibraryCheck.listed(names)}" for path, names in lacking.items() if names]
        if not links:
            return VerificationCheck.passed("systemLibraries", "Every library that the app links ships with it, belongs to the systems that it runs on or is one that a plugin requires.", source)

        detail = f'The app starts only on a system that holds every library that it links, and not every Linux holds these: {" and ".join(links)}. Open such a library while the app runs with "haylen::native::SystemLibrary", so the app starts without it, ship it with the plugin as a "{CoreContributions.PRODUCT_LIBRARY}", or name it in a "{CoreContributions.SYSTEM_LIBRARY}" of the plugin whose "need" is "required".'
        return VerificationCheck.failed("systemLibraries", detail, source)

    @staticmethod
    def origin(project: ResolvedProject, name: str) -> str:
        """Which plugins brought a file of the app, or for the executable of the app the plugins whose engine parts it links."""
        placed = (*ProductContributions.libraries(project), *ProductContributions.helpers(project))
        owners = next((binary.owners for binary in placed if binary.name == name), ())
        if owners:
            return f" of {SystemLibraryCheck.plugins(owners)}"
        if ".so" in name:
            return ""
        parts = [plugin.id for plugin in project.plugins if plugin.part(PluginPart.ENGINE) is not None]
        return f", which holds {'the engine parts' if len(parts) > 1 else 'the engine part'} of {SystemLibraryCheck.plugins(parts)}," if parts else ""

    @staticmethod
    def plugins(names: Collection[str]) -> str:
        return f"the plugin{'s' if len(names) > 1 else ''} {SystemLibraryCheck.listed(names)}"

    @staticmethod
    def listed(names: Collection[str]) -> str:
        return " and ".join(f'"{name}"' for name in names)
