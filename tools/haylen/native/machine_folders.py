import os
from collections.abc import Callable, Iterable, Mapping
from dataclasses import dataclass
from enum import StrEnum
from pathlib import Path

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.repository import Repository
from haylen.model.prepared_project import PreparedProject
from haylen.model.verification_check import VerificationCheck


class MachineFolders:
    """The folders of the machine that builds an app, which a Release build that ships names nowhere: the home folder of the person who builds it, with the tools, caches and checkouts that lie in it, the checkout of the engine with its build folders, SDKs and tools, the folder of the SDK that the app links, the CPM cache, the folder of the prebuilt packages of Varn, the toolchain of the target where it lies outside them, such as the Android NDK, the folder of the product, the folder of the app and the folders of its plugins. The compiles of the engine and of the app map them to fixed names, so the verification of a Release build reads the bytes of the code that it ships and of its symbols for each of them, as a crash report or a person who unpacks the app would, and tells from the folder that it finds which compile kept it and what to do."""

    CHECK = "paths"

    class Owner(StrEnum):
        """What a folder belongs to, which tells the compile that keeps its path: the app and the build folder of its product, a plugin, the engine with its SDK, a dependency that the engine builds with its sources and toolchains, or the machine alone."""

        APP = "app"
        PLUGIN = "plugin"
        ENGINE = "engine"
        DEPENDENCY = "dependency"
        MACHINE = "machine"

    @dataclass(frozen=True)
    class Folder:
        """A folder of the machine with what it belongs to and, for a plugin, its id."""

        path: Path
        owner: MachineFolders.Owner
        plugin: str = ""

    @dataclass(frozen=True)
    class Shipped:
        """A file that a release ships or that its symbols hold, by the name that a message shows and the reader of its bytes, such as an entry of an APK."""

        name: str
        read: Callable[[], bytes]

        @staticmethod
        def of_file(path: Path) -> MachineFolders.Shipped:
            return MachineFolders.Shipped(f"`{Repository.shown(path)}`", path.read_bytes)

        @staticmethod
        def of_folder(folder: Path) -> list[MachineFolders.Shipped]:
            """Every file of a folder, such as a dSYM bundle or a folder of symbols."""
            return [MachineFolders.Shipped.of_file(path) for path in sorted(folder.rglob("*")) if path.is_file()]

    @staticmethod
    def of(prepared: PreparedProject, environment: Mapping[str, str], toolchains: Iterable[Path] = ()) -> tuple[MachineFolders.Folder, ...]:
        """The folders of the build of a prepared product, with the folders of the toolchains that lie outside the folders of the system, such as the Android SDK."""
        owner = MachineFolders.Owner
        project = prepared.product.primary
        folders = [
            MachineFolders.Folder(Path.home(), owner.MACHINE),
            MachineFolders.Folder(Repository.ROOT, owner.ENGINE),
            MachineFolders.Folder(project.sdk.manifest.folder, owner.ENGINE),
            MachineFolders.Folder(Path(CMakeTree.cpm_cache(environment)), owner.DEPENDENCY),
        ]
        packages = environment.get("VARN_PACKAGE_CACHE")
        if packages:
            folders.append(MachineFolders.Folder(Path(packages), owner.DEPENDENCY))
        folders += [MachineFolders.Folder(toolchain, owner.DEPENDENCY) for toolchain in toolchains]
        folders += [MachineFolders.Folder(prepared.folders.root, owner.APP), MachineFolders.Folder(prepared.product.app.folder, owner.APP)]
        folders += [MachineFolders.Folder(plugin.folder, owner.PLUGIN, plugin.id) for plugin in project.plugins]
        return tuple(folders)

    @staticmethod
    def names(folders: Iterable[MachineFolders.Folder]) -> list[tuple[bytes, MachineFolders.Folder]]:
        """Each folder as the bytes of its path as written and as resolved, without a separator at its end, the longest first, so a folder inside another one is named for itself. The compilers of Windows write its paths with either separator, and a JSON file, such as a source map, writes a backslash as two."""
        found: dict[bytes, MachineFolders.Folder] = {}
        for folder in folders:
            for path in (folder.path, folder.path.resolve()):
                written = str(path).rstrip("/\\")
                for text in (written, written.replace("\\", "/"), written.replace("\\", "\\\\")) if os.name == "nt" else (written,):
                    if text:
                        found[os.fsencode(text)] = folder
        return sorted(found.items(), key=lambda item: len(item[0]), reverse=True)

    @staticmethod
    def advice(folder: MachineFolders.Folder) -> str:
        """What a person does about a file that names a folder, by what the folder belongs to."""
        owner = MachineFolders.Owner
        if folder.owner is owner.APP:
            return 'A source of the app keeps its own path, such as through "#filePath", which no map of the compiles reaches. Write the name of the file instead of its full path, and build the app again.'
        if folder.owner is owner.PLUGIN:
            return f'A source of the plugin "{folder.plugin}" keeps its own path, such as through "#filePath", which no map of the compiles reaches. Make the plugin write the name of the file instead of its full path, and build the app again.'
        if folder.owner is owner.ENGINE:
            return 'The folder holds the engine SDK or the engine that it was built from, so the SDK was built without the maps of the folders of the machine. Build the engine SDK again with "haylen sdk build", and then the app.'
        if folder.owner is owner.DEPENDENCY:
            return "The folder holds the sources or the toolchain of a library that the engine builds into its SDK, which keeps the path. Update the engine to a version that builds that library without the folders of the machine, build its SDK again and then the app."
        return 'Nothing tells which compile kept it, such as a tool of the build that a library inside the engine SDK records. Build the engine SDK again with "haylen sdk build" and then the app, and update the engine when the path stays.'

    @staticmethod
    def verify(shipped: Iterable[MachineFolders.Shipped], folders: Iterable[MachineFolders.Folder], source: str) -> VerificationCheck:
        """The check that no shipped file names a folder, which names the first file and folder that it found with what to do about it."""
        names = MachineFolders.names(folders)
        count = 0
        for item in shipped:
            data = item.read()
            named = next(((name, folder) for name, folder in names if name in data), None)
            if named is not None:
                name, folder = named
                detail = f"The file {item.name} names the folder `{Path(os.fsdecode(name)).as_posix()}` of this machine, which a crash report or anyone who unpacks the app reads. {MachineFolders.advice(folder)}"
                return VerificationCheck.failed(MachineFolders.CHECK, detail, source)
            count += 1
        files = "file" if count == 1 else "files"
        return VerificationCheck.passed(MachineFolders.CHECK, f"The {count} {files} of the code of the app and of its symbols name no folder of this machine.", source)
