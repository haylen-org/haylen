import hashlib
import io
import os
import re
import shutil
import urllib.error
import urllib.request
import zipfile
from pathlib import Path, PureWindowsPath

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.model.configuration import Configuration
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_reference import PluginReference
from haylen.resolution.plugin_lock import PluginLock


class PluginSource:
    """Finds the folder of every plugin that `haylen.json` lists: the folder `plugins/<id>/` of the app, a folder that `path` names, a git repository at the commit that `haylen.lock` pins, which it checks out once into a cache under `build/` keyed by the address and the commit, or a zip archive with the SHA-256 that `haylen.lock` pins, which it reads and unpacks once into a cache under `build/` keyed by that SHA-256."""

    COMMIT = re.compile(r"[0-9a-f]{40}")
    # The bound of the download of the archive of a plugin.
    DOWNLOAD_SECONDS = 300
    REMOTE = re.compile(r"[A-Za-z][A-Za-z0-9+.-]*://.+|[A-Za-z0-9._-]+@[A-Za-z0-9.-]+:.+")

    def __init__(self, app_folder: Path, lock: PluginLock, process: Process, terminal: Terminal) -> None:
        self.app_folder = app_folder
        self.lock = lock
        self.process = process
        self.terminal = terminal

    def folder(self, reference: PluginReference, configuration: Configuration) -> Path:
        """Returns the folder of a plugin and checks that it holds the plugin of that id. A Release build takes a git plugin only at a pinned commit and an archive only with a pinned SHA-256."""
        key = f"plugins.{reference.id}"
        copy = self.app_folder / "plugins" / reference.id
        if reference.git is not None:
            folder = self.repository_folder(reference, configuration)
        elif reference.archive is not None:
            folder = self.archive_folder(reference, configuration)
        elif reference.path is not None:
            folder = (self.app_folder / Path(reference.path).expanduser()).resolve()
        else:
            folder = copy

        if reference.is_external and copy.exists() and folder != copy.resolve():
            raise InvalidManifestError(
                f'The plugin "{reference.id}" comes from `{Repository.shown(folder)}`, while the app folder also holds `{Repository.shown(copy)}`. Delete that folder, or leave "path" and "git" out of "{key}" to use it.'
            )
        manifest = folder / PluginManifest.FILE
        if not manifest.is_file():
            raise InvalidManifestError(f'The key "{key}" names `{Repository.shown(folder)}`, which holds no "{PluginManifest.FILE}". Add the plugin with "haylen plugin add <folder or repository>".')
        return folder

    def repository_folder(self, reference: PluginReference, configuration: Configuration) -> Path:
        address = self.address(reference.git)
        ref = reference.ref or "HEAD"
        commit = ref if PluginSource.COMMIT.fullmatch(ref) else self.lock.commit(reference.id, reference.git, ref)
        if commit is None and configuration is Configuration.RELEASE:
            raise InvalidManifestError(
                f'The plugin "{reference.id}" comes from `{reference.git}` at "{ref}", which "{PluginLock.FILE}" does not pin to a commit, and a Release build takes only reproducible plugins. Pin it with "haylen plugin update {reference.id}".'
            )
        checkout = self.checkout(address, commit or ref)
        return PluginSource.inside(checkout, reference.path, f'The key "plugins.{reference.id}.path"')

    def archive_folder(self, reference: PluginReference, configuration: Configuration) -> Path:
        assert reference.archive is not None
        sha256 = self.lock.sha256(reference.id, reference.archive)
        if sha256 is None and configuration is Configuration.RELEASE:
            raise InvalidManifestError(
                f'The plugin "{reference.id}" comes from the archive `{reference.archive}`, which "{PluginLock.FILE}" does not pin to a SHA-256, and a Release build takes only reproducible plugins. Pin it with "haylen plugin update {reference.id}".'
            )
        unpacked = self.unpack(reference.id, reference.archive, sha256)
        return PluginSource.inside(unpacked, reference.path, f'The key "plugins.{reference.id}.path"')

    def unpack(self, identifier: str, archive: str, sha256: str | None) -> Path:
        """Unpacks the archive of a plugin into the folder of its SHA-256 and returns it. A pinned archive that the cache holds is never read again, and an archive whose bytes differ from its pin stops the build."""
        if sha256 is not None and (Repository.PLUGIN_ARCHIVES / sha256).is_dir():
            return Repository.PLUGIN_ARCHIVES / sha256

        data = self.read_archive(archive)
        found = hashlib.sha256(data).hexdigest()
        if sha256 is not None and found != sha256:
            raise InvalidManifestError(
                f'The archive `{archive}` of the plugin "{identifier}" has the SHA-256 "{found}", while "{PluginLock.FILE}" pins "{sha256}". Check the archive, or pin the one it holds now with "haylen plugin update {identifier}".'
            )
        return self.extract(archive, data, found)

    def extract(self, archive: str, data: bytes, sha256: str) -> Path:
        folder = Repository.PLUGIN_ARCHIVES / sha256
        if folder.is_dir():
            return folder

        # The archive unpacks beside its folder and takes its place in one rename, so an interrupted unpack leaves no folder that looks complete.
        partial = folder.with_name(f"{sha256}.{os.getpid()}.part")
        if partial.exists():
            shutil.rmtree(partial)
        partial.mkdir(parents=True)
        try:
            with zipfile.ZipFile(io.BytesIO(data)) as package:
                package.extractall(partial)
        except zipfile.BadZipFile:
            shutil.rmtree(partial)
            raise InvalidManifestError(f"The plugin archive `{archive}` is no zip file. Name the zip file that holds the plugin.") from None
        if folder.is_dir():
            shutil.rmtree(partial)
        else:
            partial.replace(folder)
        return folder

    def read_archive(self, archive: str) -> bytes:
        """Reads an archive from its https address or from its path relative to the app folder."""
        if not PluginSource.REMOTE.fullmatch(archive):
            path = (self.app_folder / Path(archive).expanduser()).resolve()
            if not path.is_file():
                raise InvalidManifestError(f'The plugin archive `{Repository.shown(path)}` does not exist. Check the path in "archive", relative to the app folder.')
            return path.read_bytes()
        if not archive.startswith("https://"):
            raise InvalidManifestError(f'The plugin archive `{archive}` is no https address. Name it with "https://", so nothing on the way changes it.')

        self.terminal.step(f"Downloading the plugin archive `{archive}`")
        try:
            with urllib.request.urlopen(archive, timeout=PluginSource.DOWNLOAD_SECONDS) as answer:
                return answer.read()
        except urllib.error.HTTPError as error:
            raise BuildError(f'The download of the plugin archive `{archive}` failed with the status {error.code}. Check the address in "archive".') from None
        except OSError as error:
            reason = error.reason if isinstance(error, urllib.error.URLError) else error
            raise BuildError(f'The download of the plugin archive `{archive}` failed with "{reason}". Check the network of this machine and the address in "archive".') from None

    def fetch_archive(self, archive: str) -> tuple[str, Path]:
        """Reads the archive of a plugin as it is now and unpacks it, and returns its SHA-256, which `plugin add` and `plugin update` pin, with the folder it unpacked into."""
        data = self.read_archive(archive)
        sha256 = hashlib.sha256(data).hexdigest()
        return sha256, self.extract(archive, data, sha256)

    def address(self, git: str) -> str:
        """Returns the address of a repository: a remote as it is, or a local repository relative to the app folder."""
        if PluginSource.REMOTE.fullmatch(git):
            return git
        return str((self.app_folder / Path(git).expanduser()).resolve())

    def checkout(self, address: str, ref: str) -> Path:
        """Fetches a repository at a branch, tag or commit into its checkout and returns it. A checkout of a commit is fetched once, since a commit never changes."""
        checkout = Repository.PLUGIN_CHECKOUTS / hashlib.sha256(f"{address}\n{ref}".encode()).hexdigest()[:16]
        if PluginSource.COMMIT.fullmatch(ref) and (checkout / ".git").is_dir() and self.holds(checkout, ref):
            return checkout

        self.terminal.step(f'Fetching the plugin repository `{address}` at "{ref}"')
        try:
            if not (checkout / ".git").is_dir():
                checkout.mkdir(parents=True, exist_ok=True)
                self.process.run(["git", "init", "--quiet", checkout])
            self.process.run(["git", "-C", checkout, "fetch", "--quiet", "--depth", "1", address, ref])
            self.process.run(["git", "-C", checkout, "checkout", "--quiet", "--force", "FETCH_HEAD"])
            self.process.run(["git", "-C", checkout, "clean", "--quiet", "-ffdx"])
        except BuildError as error:
            raise BuildError(
                f'The plugin repository `{address}` cannot be fetched at "{ref}". Check the address in "git" and the branch, tag or commit in "ref".',
                details=error.details,
            ) from error
        return checkout

    def holds(self, checkout: Path, commit: str) -> bool:
        """Whether a checkout is at a commit, which one whose fetch failed, such as without a network, is not, since it holds no commit yet."""
        answer = self.process.attempt(["git", "-C", checkout, "rev-parse", "HEAD"])
        return answer.code == 0 and answer.text.strip() == commit

    def head(self, checkout: Path) -> str:
        return self.process.capture(["git", "-C", checkout, "rev-parse", "HEAD"]).strip()

    def resolve_commit(self, reference: PluginReference) -> str:
        """Fetches the ref of a git plugin and returns the commit it names now, which `plugin add` and `plugin update` pin."""
        checkout = self.checkout(self.address(reference.git), reference.ref or "HEAD")
        return self.head(checkout)

    @staticmethod
    def inside(checkout: Path, path: str | None, subject: str) -> Path:
        """Returns the folder that `path` names inside a checkout, refusing one that leads outside it through an absolute path, `..` or a symbolic link. The subject names where the path comes from, such as a key of `haylen.json` or an option."""
        if path is None:
            return checkout
        folder = (checkout / path).resolve()
        windows = PureWindowsPath(path)
        if windows.anchor or ".." in windows.parts or not folder.is_relative_to(checkout.resolve()):
            raise InvalidManifestError(
                f'{subject} names the folder "{path}" of a git repository or an archive, which leads outside it. Name a folder inside it, relative to its root, such as "camera".'
            )
        return folder
