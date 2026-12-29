import hashlib
import os
import shutil
import tarfile
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.folders import Folders
from haylen.core.terminal import Terminal


class Download:
    """Downloads the pinned tools of the builds into `.tools`, each checked against its pinned SHA-256 and moved into place only once it is complete, so an interrupted download never leaves a tool that seems installed. It never downloads a proprietary SDK or accepts a license."""

    @staticmethod
    def file(url: str, target: Path, sha256: str, terminal: Terminal) -> None:
        target.parent.mkdir(parents=True, exist_ok=True)
        terminal.step(f"Downloading `{url}`")
        try:
            urllib.request.urlretrieve(url, target)
        except OSError as error:
            target.unlink(missing_ok=True)
            reason = error.reason if isinstance(error, urllib.error.URLError) and not isinstance(error, urllib.error.HTTPError) else error
            raise MissingToolchainError(f'The download of `{url}` failed with "{reason}". Check the network of this machine and try again.') from None
        with target.open("rb") as downloaded:
            digest = hashlib.file_digest(downloaded, "sha256").hexdigest()
        if digest != sha256:
            target.unlink()
            raise MissingToolchainError(f'The download of `{url}` does not match its pinned SHA-256 "{sha256}", so it was deleted. Try again, and if it still differs, the file on the server changed.')

    @staticmethod
    def archive(url: str, sha256: str, folder: Path, held: Path, root: str, terminal: Terminal, *, runnable: bool = True) -> None:
        """Downloads a pinned zip or tar and unpacks it into `folder`, taking the folder `root` of the archive when it names one. The file `held` of the folder tells that it is whole, the executable of a tool, which becomes runnable, or any file of an archive that no tool runs, such as test data, with `runnable` off."""
        partial = folder.with_name(f"{folder.name}.{os.getpid()}.part")
        archive = partial.with_name(f"{partial.name}{Path(url).suffix}")
        try:
            Download.file(url, archive, sha256, terminal)
            Download.unpack(archive, partial)
        except BaseException:
            archive.unlink(missing_ok=True)
            shutil.rmtree(partial, ignore_errors=True)
            raise
        archive.unlink()

        unpacked = partial / root if root else partial
        if runnable:
            (unpacked / held.relative_to(folder)).chmod(0o755)
        if held.exists():
            # Another command filled the folder while this one unpacked the archive.
            shutil.rmtree(partial)
            return
        # A folder without this file is what an unpack that stopped halfway left.
        Folders.remove(folder)
        unpacked.replace(folder)
        if root:
            partial.rmdir()

    @staticmethod
    def unpack(archive: Path, folder: Path) -> None:
        if zipfile.is_zipfile(archive):
            with zipfile.ZipFile(archive) as package:
                package.extractall(folder)
            return
        with tarfile.open(archive) as package:
            package.extractall(folder, filter="data")
