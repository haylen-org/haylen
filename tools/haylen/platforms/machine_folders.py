import os
from collections.abc import Iterable, Mapping
from pathlib import Path

from haylen.core.repository import Repository
from haylen.native.cmake_tree import CMakeTree
from haylen.platforms.verification_check import VerificationCheck


class MachineFolders:
    """The folders of the machine that builds an app, which a Release build that ships names nowhere: the checkout of the engine with its build folders and SDKs, the folder of the app, the folder of the SDK that the app links, the CPM cache and the folder of the prebuilt packages of Varn. The compiles of the engine and of the app map them to fixed names, so the verification of a Release build reads the bytes of the shipped binary and of its symbols for each of them, as a crash report or a person who unpacks the app would."""

    CHECK = "paths"

    @staticmethod
    def of(app: Path, sdk: Path, environment: Mapping[str, str]) -> tuple[Path, ...]:
        folders = [Repository.ROOT, app, sdk, Path(CMakeTree.cpm_cache(environment))]
        packages = environment.get("VARN_PACKAGE_CACHE")
        if packages:
            folders.append(Path(packages))
        return tuple(folders)

    @staticmethod
    def names(folders: Iterable[Path]) -> list[bytes]:
        """Each folder as the bytes of its path as written and as resolved, without a separator at its end, the longest first, so a folder inside another one is named for itself."""
        found = set()
        for folder in folders:
            for path in (folder, folder.resolve()):
                text = os.fsencode(path.as_posix().rstrip("/"))
                if text:
                    found.add(text)
        return sorted(found, key=len, reverse=True)

    @staticmethod
    def verify(files: Iterable[Path], folders: Iterable[Path], source: str) -> VerificationCheck:
        """The check that no file names a folder, which names the first file and folder that it found."""
        names = MachineFolders.names(folders)
        shown = []
        for file in files:
            data = file.read_bytes()
            named = next((name for name in names if name in data), None)
            if named is not None:
                detail = f'The file `{Repository.shown(file)}` names the folder `{os.fsdecode(named)}` of this machine, which a crash report or anyone who unpacks the app reads. Build the engine SDK again with "haylen sdk build" and then the app.'
                return VerificationCheck.failed(MachineFolders.CHECK, detail, source)
            shown.append(f"`{Repository.shown(file)}`")
        return VerificationCheck.passed(MachineFolders.CHECK, f"The files {' and '.join(shown)} name no folder of this machine.", source)
