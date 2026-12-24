from pathlib import Path
from typing import ClassVar

from haylen.content.release_entry import ReleaseEntry
from haylen.content.release_package import ReleasePackage
from haylen.content.release_tool import ReleaseTool
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.verification_check import VerificationCheck
from haylen.model.verification_report import VerificationReport
from haylen.native.elf_file import ElfFile
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.native.machine_folders import MachineFolders
from haylen.native.symbol_resolution import SymbolResolution
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.desktop_product_files import DesktopProductFiles
from haylen.platforms.desktop.pdb_symbols import PdbSymbols
from haylen.platforms.desktop.windows_resources import WindowsResources


class DesktopVerifier:
    """Checks an installed Windows or Linux app: the protected release and the symbols of a Release build, and what only a desktop knows, the executable, the package and the native libraries where the engine finds them, the application manifest of a Windows executable with what the engine needs from it, and the desktop entry of a Linux app named after its identifier."""

    SOURCE = "desktop"
    # What the engine needs from the application manifest of a Windows executable, each with the text that shows it in the manifest.
    WINDOWS_MANIFEST_NEEDS: ClassVar[dict[str, str]] = {
        "the Common Controls of version 6, which give the task dialogs and the controls that native libraries show the current look of Windows": "Microsoft.Windows.Common-Controls",
        "UTF-8 as the code page of the process, which the text of Haylen needs": ">UTF-8</activeCodePage>",
    }

    # The number of the sections of an executable that a failed check of a stripped release lists.
    LISTED_SECTIONS = 3

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def verify(self, product: BuildProduct) -> VerificationReport:
        resolved = product.prepared.product
        app = DesktopApp.of_product(resolved)
        layout = DesktopLayout.of(resolved.platform, app, product.path)
        folders = product.prepared.folders
        checks = DesktopVerifier.checks(resolved.platform, app, layout, resolved.configuration, HostNativeLibraries.folder(folders), DesktopProductFiles.folder(folders))
        if resolved.configuration is Configuration.RELEASE:
            source = ReleasePackage.of(resolved)
            checks += ReleaseTool.of(self.context, resolved).inspection(source).checks(ReleaseEntry.of_folder(product.path), layout.package)
            checks += self.symbols(product, layout)
        return VerificationReport(checks=tuple(checks))

    def symbols(self, product: BuildProduct, layout: DesktopLayout) -> list[VerificationCheck]:
        """Checks that the executable of a release ships stripped on Linux and that its symbols resolve an address of the engine: the debug file on Linux, whose line tables the tooling reads, and the PDB with DbgHelp on Windows. On Linux the executable, the native libraries beside it and the debug file name no folder of this machine, while MSVC keeps the full paths of the sources of a Windows build, which no documented option maps."""
        folder = product.prepared.folders.symbols
        if product.prepared.product.platform == "windows":
            pdb = folder / f"{layout.executable.stem}.pdb"
            return [SymbolResolution.verify(PdbSymbols().resolve(pdb), pdb, DesktopVerifier.SOURCE)]

        checks = []
        unstripped = ElfFile.read(layout.executable).unstripped_sections()
        if unstripped:
            listed = ", ".join(f'"{name}"' for name in unstripped[: DesktopVerifier.LISTED_SECTIONS])
            checks.append(
                VerificationCheck.failed(
                    "stripped", f"The executable `{Repository.shown(layout.executable)}` ships the sections {listed}, which only its debug file holds. Build the app again.", DesktopVerifier.SOURCE
                )
            )
        debug = folder / f"{layout.executable.name}.debug"
        checks.append(SymbolResolution.verify(ElfFile.read(debug).engine_function(), debug, DesktopVerifier.SOURCE))
        folders = MachineFolders.of(product.prepared, self.context.environment)
        libraries = sorted(path for path in layout.libraries.glob("*") if path.is_file())
        shipped = [MachineFolders.Shipped.of_file(path) for path in (layout.executable, *libraries, debug)]
        checks.append(MachineFolders.verify(shipped, folders, DesktopVerifier.SOURCE))
        return checks

    @staticmethod
    def checks(platform: str, app: DesktopApp, layout: DesktopLayout, configuration: Configuration, native: Path, files: Path) -> list[VerificationCheck]:
        failed = []
        executable = layout.executable
        if not executable.is_file():
            failed.append(f'The built app lacks its executable "{layout.executable_path}". The project of the app builds and installs it, so prepare the app again.')
        if platform == "linux" and not (layout.folder / "bin" / app.executable).is_file():
            failed.append(f'The built app lacks "bin/{app.executable}", by which desktops and terminals start it by name. The project of the app installs it, so prepare the app again.')
        if configuration is Configuration.DEBUG and not (layout.folder / layout.package / "haylen.json").is_file():
            failed.append(f'The built app lacks the package of the app in "{layout.package}", where the engine opens it.')
        for library in sorted(native.iterdir()) if native.is_dir() else []:
            if not (layout.libraries / library.name).exists():
                failed.append(f'The built app lacks the native library "{library.name}" in "{layout.libraries_path or "."}", where "native.load" finds it.')
        for file in sorted(path for path in files.rglob("*") if path.is_file()) if files.is_dir() else []:
            relative = file.relative_to(files).as_posix()
            if not (layout.folder / layout.home / relative).is_file():
                failed.append(f'The built app lacks the file "{relative}" that a plugin puts into the folder of the app. The project of the app installs it, so prepare the app again.')

        if platform == "windows" and executable.is_file():
            manifest = b"".join(WindowsResources.read(executable.read_bytes(), WindowsResources.MANIFEST)).decode("utf-8", "replace")
            for need, marker in DesktopVerifier.WINDOWS_MANIFEST_NEEDS.items():
                if marker not in manifest:
                    failed.append(f'The application manifest of the executable lacks {need}. Keep the manifest of the engine that "haylen_add_app" adds.')
        entry = layout.folder / "share" / "applications" / f"{app.identifier}.desktop"
        if platform == "linux" and not entry.is_file():
            failed.append(f'The built app lacks the desktop entry "share/applications/{app.identifier}.desktop", by which Linux desktops find the name and the icon of the window of the app.')

        if failed:
            return [VerificationCheck.failed("desktop", problem, DesktopVerifier.SOURCE) for problem in failed]
        return [
            VerificationCheck.passed(
                "desktop",
                f"The app `{Repository.shown(layout.folder)}` holds its executable, its package, its native libraries and the files of its plugins where the engine finds them.",
                DesktopVerifier.SOURCE,
            )
        ]
