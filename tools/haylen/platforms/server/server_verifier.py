from pathlib import Path

from haylen.content.release_entry import ReleaseEntry
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.native.c_library_check import CLibraryCheck
from haylen.native.elf_file import ElfFile
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.machine_folders import MachineFolders
from haylen.native.symbol_resolution import SymbolResolution
from haylen.pipeline.product_files import ProductFiles
from haylen.pipeline.system_library_check import SystemLibraryCheck
from haylen.platforms.server.server_project import ServerProject
from haylen.toolchains.linux_sysroot import LinuxSysroot


class ServerVerifier:
    """Checks an installed server: its executable, the package of a Debug build in `app`, the native libraries and the files of the plugins next to the executable, the libraries of the system that a Linux server links, and for a Release build, which only Linux builds, the protected release, an executable without its symbols, a debug file that resolves the engine and no need of a newer C library than the server runs on, with no folder of this machine in what ships."""

    SOURCE = "server"
    PACKAGE = "app"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def verify(self, product: BuildProduct) -> VerificationReport:
        resolved = product.prepared.product
        executable = product.path / ServerProject.program(resolved)
        failed = []
        if not executable.is_file():
            failed.append(f'The built server lacks its executable "{executable.name}". The project of the server builds and installs it, so prepare the app again.')
        if resolved.configuration is Configuration.DEBUG and not (product.path / ServerVerifier.PACKAGE / "haylen.json").is_file():
            failed.append(f'The built server lacks the package of the app in "{ServerVerifier.PACKAGE}", where the engine opens it.')
        native = HostNativeLibraries.folder(product.prepared.folders)
        for library in sorted(native.iterdir()) if native.is_dir() else []:
            if not (product.path / library.name).exists():
                failed.append(f'The built server lacks the native library "{library.name}" next to its executable, where "native.load" finds it.')
        for relative in ProductFiles.missing(ProductFiles.folder(product.prepared.folders), product.path):
            failed.append(f'The built server lacks the file "{relative}" that a plugin puts into the folder of the server. The project of the server installs it, so prepare the app again.')
        checks = [VerificationCheck.failed("server", message, ServerVerifier.SOURCE) for message in failed]
        if not failed:
            checks.append(
                VerificationCheck.passed(
                    "server", f"The server `{Repository.shown(executable)}` holds its executable, its package, its native libraries and the files of its plugins.", ServerVerifier.SOURCE
                )
            )
        if resolved.platform == "linux":
            checks.append(SystemLibraryCheck.verify(resolved.primary, product.path, LinuxSysroot.libraries(self.context), ServerVerifier.SOURCE))

        if resolved.configuration is Configuration.RELEASE:
            source = ReleasePackage.of(resolved)
            checks += ReleaseTool.of(self.context, resolved).inspection(source, resolved.platform).checks(ReleaseEntry.of_folder(product.path), ServerVerifier.PACKAGE)
            checks += self.symbols(product, executable)
            checks.append(CLibraryCheck.verify(product.path, str(resolved.primary.minimum_system_version.value), ServerVerifier.SOURCE))
        return VerificationReport(checks=tuple(checks))

    def symbols(self, product: BuildProduct, executable: Path) -> list[VerificationCheck]:
        """Checks that the executable of a Linux release ships without its symbols, that its debug file resolves an address of the engine and that the executable, the native libraries next to it and the debug file name no folder of this machine."""
        checks = []
        unstripped = ElfFile.read(executable).unstripped_sections()
        if unstripped:
            checks.append(
                VerificationCheck.failed(
                    "stripped", f"The executable `{Repository.shown(executable)}` ships the symbols that only its debug file holds. Build the server again.", ServerVerifier.SOURCE
                )
            )
        debug = product.prepared.folders.symbols / f"{executable.name}.debug"
        checks.append(SymbolResolution.verify(ElfFile.read(debug).engine_function(), debug, ServerVerifier.SOURCE))
        folders = MachineFolders.of(product.prepared, self.context.environment)
        libraries = sorted(path for path in product.path.glob("*.so") if path.is_file())
        shipped = [MachineFolders.Shipped.of_file(path) for path in (executable, *libraries, debug)]
        checks.append(MachineFolders.verify(shipped, folders, ServerVerifier.SOURCE))
        return checks
