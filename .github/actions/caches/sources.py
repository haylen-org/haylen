import hashlib
import json
import os
import re
import subprocess
import sys
import tarfile
import tempfile
import time
from collections.abc import Iterable, Iterator
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


class DependencySources:
    """Restores and saves the sources of the dependencies that CPM downloads, one archive in the bucket of the compiler cache for each source folder of the cache of CPM, named after the identity that CPM gives the pin of the folder.

    A source is named "<package>/origin-<hash>" when CPM names its folder after the hash of its origin, the address and the SHA-256 of its archive, and "<package>/key-<key>" when the build names its folder with a key of its own, such as the key of a patched package. The command "restore <system> <pins>" restores the sources that the lists of the bucket name for the system and the hash of the pins, or for the newest pins of the system when the bucket holds no list of these. The command "save", the last step of a job that succeeded, saves each source that the CMake trees of the job used, that CPM downloaded in the job and that the bucket lacks, with the list of the sources that the trees used. A save only creates keys and never replaces an object, so a run of any branch adds the sources of its new pins and leaves every other source as it is.
    """

    PREFIX = "dependencies/sources"
    STATE = "haylen-sources.json"
    TRANSFERS = 8
    # CPM records the folder of every package it adds in the cache of the CMake tree.
    SOURCE_FOLDER = re.compile(r"^CPM_PACKAGE_.+_SOURCE_DIR:INTERNAL=(.+)$")
    # The folders of the workspace that hold no CMake tree, which the search for the caches of the trees skips.
    SKIPPED = (".git", ".cache", ".tools")

    class Bucket:
        """The bucket of the compiler cache, which the AWS CLI of the runner reaches through its S3 API with the token of the job."""

        def __init__(self, name: str, endpoint: str, region: str) -> None:
            self.name = name
            self.endpoint = endpoint
            # The S3 API of R2 checks the checksums that a request asks for, and the AWS CLI asks for them only where the API requires them.
            self.environment = {**os.environ, "AWS_DEFAULT_REGION": region, "AWS_REQUEST_CHECKSUM_CALCULATION": "when_required", "AWS_RESPONSE_CHECKSUM_VALIDATION": "when_required"}

        def list(self, prefix: str) -> dict[str, str]:
            """Maps the key of every object under the prefix to the time it was stored."""
            answer = self.run(["s3api", "list-objects-v2", "--bucket", self.name, "--prefix", prefix, "--output", "json"])
            listing = json.loads(answer) if answer.strip() else {}
            return {item["Key"]: item["LastModified"] for item in listing.get("Contents", [])}

        def download(self, key: str, path: Path) -> None:
            # One request of the whole object, since R2 refuses the ranged requests of "aws s3 cp" for an object of no bytes.
            self.run(["s3api", "get-object", "--bucket", self.name, "--key", key, str(path)])

        def create(self, path: Path, key: str) -> bool:
            """Stores the file under a key that the bucket does not hold, and tells whether it did, since the bucket refuses the write once another job stored the key first."""
            result = self.call(["s3api", "put-object", "--bucket", self.name, "--key", key, "--body", str(path), "--if-none-match", "*"])
            if result.returncode != 0 and "PreconditionFailed" in result.stderr:
                return False
            self.check(result)
            return True

        def run(self, arguments: list[str]) -> str:
            result = self.call(arguments)
            self.check(result)
            return result.stdout

        def call(self, arguments: list[str]) -> subprocess.CompletedProcess[str]:
            command = ["aws", *arguments, "--endpoint-url", self.endpoint]
            return subprocess.run(command, env=self.environment, capture_output=True, text=True, check=False)

        def check(self, result: subprocess.CompletedProcess[str]) -> None:
            if result.returncode != 0:
                sys.exit(f'::error::The bucket "{self.name}" did not answer the command "aws {result.args[1]} {result.args[2]}": {result.stderr.strip()}')

    def __init__(self, bucket: DependencySources.Bucket, cache: Path, workspace: Path, temporary: Path) -> None:
        self.bucket = bucket
        self.cache = cache
        self.workspace = workspace
        self.temporary = temporary
        self.state = temporary / DependencySources.STATE

    @staticmethod
    def main() -> None:
        bucket = DependencySources.Bucket(os.environ["SCCACHE_BUCKET"], os.environ["SCCACHE_ENDPOINT"], os.environ["SCCACHE_REGION"])
        sources = DependencySources(bucket, Path(os.environ["CPM_SOURCE_CACHE"]), Path(os.environ["GITHUB_WORKSPACE"]), Path(os.environ["RUNNER_TEMP"]))
        command = sys.argv[1:]
        if len(command) == 3 and command[0] == "restore":
            sources.restore(command[1], command[2])
        elif command == ["save"]:
            sources.save()
        else:
            sys.exit('Run the script with "restore <system> <pins>" or with "save".')

    @staticmethod
    def prefix(system: str) -> str:
        return f"{DependencySources.PREFIX}/{system}/"

    @staticmethod
    def package_key(system: str, source: str) -> str:
        return f"{DependencySources.prefix(system)}packages/{source}.tar.zst"

    @staticmethod
    def listing(sources: Iterable[str]) -> str:
        return "".join(f"{source}\n" for source in sorted(sources))

    @staticmethod
    def list_key(system: str, pins: str, listing: str) -> str:
        """The key of a list of sources, named after the hash of the list, so every job that used the same sources writes the same key."""
        digest = hashlib.sha256(listing.encode()).hexdigest()[:16]
        return f"{DependencySources.prefix(system)}lists/{pins}/{digest}.txt"

    def restore(self, system: str, pins: str) -> None:
        objects = self.bucket.list(DependencySources.prefix(system))
        lists = DependencySources.lists(objects, system, pins)
        wanted = sorted({line for key in lists for line in self.read_list(key)})

        present = [source for source in wanted if DependencySources.package_key(system, source) in objects]
        for source in sorted(set(wanted) - set(present)):
            print(f'The bucket holds no source "{source}" yet.')
        # The folders are named one after the other, since the short folders of the sources of one package must differ, and then filled side by side.
        folders = [self.folder(source) for source in present]
        with ThreadPoolExecutor(DependencySources.TRANSFERS) as pool:
            list(pool.map(self.restore_source, [system] * len(present), present, folders))

        print(f"Restored {len(present)} of the {len(wanted)} sources that the lists of the bucket name.")
        self.state.write_text(json.dumps({"system": system, "pins": pins, "restored": present}), encoding="utf-8")

    def read_list(self, key: str) -> list[str]:
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            path = Path(temporary) / "list.txt"
            self.bucket.download(key, path)
            return path.read_text(encoding="utf-8").splitlines()

    @staticmethod
    def lists(objects: dict[str, str], system: str, pins: str) -> list[str]:
        """The keys of the lists of sources that a job of the pins restores: the lists of the pins, or the lists of the newest pins of the system that the bucket holds."""
        folder = f"{DependencySources.prefix(system)}lists/"
        every = [key for key in objects if key.startswith(folder)]
        exact = [key for key in every if key.startswith(f"{folder}{pins}/")]
        if exact:
            return exact
        if not every:
            print("The bucket holds no list of sources of the system yet, so the job downloads every source.")
            return []

        newest = max(every, key=lambda key: objects[key])
        newest_pins = newest.removeprefix(folder).split("/")[0]
        print(f'The bucket holds no list of sources of the pins "{pins}" yet, so the job restores the sources of the newest pins "{newest_pins}" and downloads those that changed.')
        return [key for key in every if key.startswith(f"{folder}{newest_pins}/")]

    def folder(self, source: str) -> Path:
        """The folder of the cache of CPM that a source restores into, which CPM finds for its pin: the folder of its key, or the shortest start of the hash of its origin that no other source of the package names, whose hash the file next to the folder holds, as CPM names it."""
        package, identity = source.split("/")
        kind, pin = identity.split("-", 1)
        if kind == "key":
            return self.cache / package / pin

        folders = self.cache / package
        length = next(length for length in range(4, len(pin) + 1, 4) if not (folders / f"{pin[:length]}.hash").exists())
        folders.mkdir(parents=True, exist_ok=True)
        (folders / f"{pin[:length]}.hash").write_text(pin, encoding="utf-8")
        return folders / pin[:length]

    def restore_source(self, system: str, source: str, folder: Path) -> None:
        start = time.monotonic()
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            archive = Path(temporary) / "source.tar.zst"
            self.bucket.download(DependencySources.package_key(system, source), archive)
            with tarfile.open(archive, "r:zst") as contents:
                contents.extractall(folder, filter="data")
        print(f'Restored the source "{source}" in {time.monotonic() - start:.0f} seconds.')

    def save(self) -> None:
        state = json.loads(self.state.read_text(encoding="utf-8"))
        system = state["system"]
        used = self.used_sources()
        objects = self.bucket.list(DependencySources.prefix(system))

        # Only a source that CPM downloaded in this job, after it checked the archive against the SHA-256 of its pin, is saved, and only under a key that the bucket lacks.
        downloaded = sorted(set(used) - set(state["restored"]))
        for source in downloaded:
            print(f'The job downloaded the source "{source}" from its origin.')
            if DependencySources.package_key(system, source) not in objects:
                self.save_source(system, source, used[source])

        if not used:
            print("The CMake trees of the job used no sources, so it saves no list.")
            return

        listing = DependencySources.listing(used)
        list_key = DependencySources.list_key(system, state["pins"], listing)
        if list_key not in objects:
            with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
                path = Path(temporary) / "list.txt"
                path.write_text(listing, encoding="utf-8")
                created = self.bucket.create(path, list_key)
            if created:
                print(f'Saved the list of the {len(used)} sources of the job as "{list_key}".')
        print(f"The CMake trees of the job used {len(used)} sources: {len(used) - len(downloaded)} came from the bucket and {len(downloaded)} from their origins.")

    def save_source(self, system: str, source: str, folder: Path) -> None:
        start = time.monotonic()
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            archive = Path(temporary) / "source.tar.zst"
            # Windows extracts no symbolic link whose target comes later in an archive, so its archives hold the files that the links name.
            with tarfile.open(archive, "w:zst", level=3, dereference=sys.platform == "win32") as contents:
                contents.add(folder, arcname=".")
            created = self.bucket.create(archive, DependencySources.package_key(system, source))
        if not created:
            print(f'Another job saved the source "{source}" first, so the bucket keeps that copy.')
            return
        print(f'Saved the source "{source}" in {time.monotonic() - start:.0f} seconds.')

    def used_sources(self) -> dict[str, Path]:
        """Maps each source of the cache of CPM that a CMake tree of the job used to its folder."""
        cache = self.cache.resolve()
        used = {}
        for tree in self.build_caches():
            for line in tree.read_text(encoding="utf-8", errors="replace").splitlines():
                match = DependencySources.SOURCE_FOLDER.match(line)
                if not match:
                    continue
                folder = Path(match[1]).resolve()
                if not folder.is_relative_to(cache):
                    continue
                if len(folder.relative_to(cache).parts) != 2:
                    sys.exit(f"::error::The CMake tree of `{tree.parent}` takes the source `{folder}`, which is no folder of a package of the cache of CPM.")
                used[DependencySources.identity(folder)] = folder
        return used

    def build_caches(self) -> Iterator[Path]:
        for folder, folders, files in self.workspace.walk():
            folders[:] = [name for name in folders if name not in DependencySources.SKIPPED]
            if "CMakeCache.txt" in files:
                yield folder / "CMakeCache.txt"

    @staticmethod
    def identity(folder: Path) -> str:
        """The source of a folder of the cache of CPM: its package and the hash of its origin, which the file next to a folder named after the start of that hash holds, or else the key that names the folder."""
        hash_file = folder.with_name(f"{folder.name}.hash")
        if hash_file.exists():
            return f"{folder.parent.name}/origin-{hash_file.read_text(encoding='utf-8').strip()}"
        return f"{folder.parent.name}/key-{folder.name}"


if __name__ == "__main__":
    DependencySources.main()
