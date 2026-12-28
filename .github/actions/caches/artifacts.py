import hashlib
import json
import os
import sys
import tarfile
import tempfile
import time
from pathlib import Path

from bucket import Bucket


class GradleArtifacts:
    """Restores and saves the artifacts and the metadata that Gradle downloads from the Maven repositories, one archive in the bucket of the compiler cache for each set of them, so a job asks the repositories, which refuse a client that asks too often, only for what no job of the same pins downloaded yet.

    The command "restore <kind> <system> <pins>" restores the archive of the job that the kind names, or else the largest one of any job with the same pins, since the builds of the jobs share most of their artifacts. The command "save <outcome>" uploads an archive once Gradle downloaded something that the restore did not bring, and otherwise nothing. The archive of a job that succeeded, whose name starts with "whole-", holds everything that its builds need, and the one of a job that failed, whose name starts with "part-", what it had come to, so the next run goes on from there. A save only creates keys and never replaces an object.

    Gradle checks every artifact against the SHA-256 of the verification metadata of its project whenever it takes one, also from this folder, and the hash of that metadata is part of the pins, so no archive gives a build anything else than its pins name.
    """

    PREFIX = "dependencies/gradle"
    STATE = "haylen-gradle-artifacts.json"
    ARTIFACTS = "files-2.1"
    # The folder of the metadata carries the version of its layout, which follows the version of Gradle.
    METADATA = "metadata-*"
    WHOLE = "whole-"
    PART = "part-"
    # The outcome of a job that succeeded, as GitHub names it.
    SUCCEEDED = "success"

    def __init__(self, bucket: Bucket, folder: Path, temporary: Path) -> None:
        self.bucket = bucket
        self.folder = folder
        self.temporary = temporary
        self.state = temporary / GradleArtifacts.STATE

    @staticmethod
    def main() -> None:
        artifacts = GradleArtifacts(Bucket.of_job(), Path(".cache/gradle/caches/modules-2"), Path(os.environ["RUNNER_TEMP"]))
        command = sys.argv[1:]
        try:
            if len(command) == 4 and command[0] == "restore":
                artifacts.restore(command[1], f"{command[2]}/{command[3]}")
            elif len(command) == 2 and command[0] == "save":
                artifacts.save(command[1] == GradleArtifacts.SUCCEEDED)
            else:
                sys.exit('Run the script with "restore <kind> <system> <pins>" or with "save <outcome>".')
        except Bucket.Error as failure:
            sys.exit(f"::error::{failure}")

    def restore(self, kind: str, pins: str) -> None:
        objects = self.bucket.list(f"{GradleArtifacts.PREFIX}/{pins}/")
        whole = [key for key in objects if key.startswith(f"{GradleArtifacts.PREFIX}/{pins}/{kind}/{GradleArtifacts.WHOLE}")]
        key = max(whole or objects, key=lambda key: objects[key].size, default=None)
        if key is None:
            print("The bucket holds no artifacts of these pins of Gradle yet, so the job downloads every one.")
        else:
            self.fetch(key, objects[key].size)
        self.state.write_text(json.dumps({"start": f"{GradleArtifacts.PREFIX}/{pins}/{kind}/", "artifacts": self.artifacts()}), encoding="utf-8")

    def fetch(self, key: str, size: int) -> None:
        start = time.monotonic()
        self.folder.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            archive = Path(temporary) / "artifacts.tar.zst"
            self.bucket.download(key, size, archive)
            with tarfile.open(archive, "r|zst") as contents:
                contents.extractall(self.folder, filter="data")
        print(f'Restored {len(self.artifacts())} artifacts of Gradle from "{key}" of {size} bytes in {time.monotonic() - start:.0f} seconds.')

    def save(self, succeeded: bool) -> None:
        if not self.state.is_file():
            print("The job keeps no artifacts of Gradle.")
            return
        state = json.loads(self.state.read_text(encoding="utf-8"))
        held = self.artifacts()
        downloaded = len(set(held) - set(state["artifacts"]))
        if not downloaded:
            print(f"Gradle downloaded nothing besides the {len(held)} artifacts that the job restored, so the job uploads nothing.")
            return

        start = time.monotonic()
        digest = hashlib.sha256("".join(f"{name}\n" for name in held).encode()).hexdigest()[:16]
        key = f"{state['start']}{GradleArtifacts.WHOLE if succeeded else GradleArtifacts.PART}{digest}.tar.zst"
        with tempfile.TemporaryDirectory(dir=self.temporary) as temporary:
            archive = Path(temporary) / "artifacts.tar.zst"
            with tarfile.open(archive, "w:zst") as contents:
                for path in (self.folder / GradleArtifacts.ARTIFACTS, *sorted(self.folder.glob(GradleArtifacts.METADATA))):
                    contents.add(path, path.name)
            size = archive.stat().st_size
            created = self.bucket.create(archive, key)
        if created:
            print(f'Saved {len(held)} artifacts of Gradle, {downloaded} of them new, as "{key}" of {size} bytes in {time.monotonic() - start:.0f} seconds.')
        else:
            print(f'Another job saved the artifacts "{key}" first, so the bucket keeps that copy.')

    def artifacts(self) -> list[str]:
        """The path of every artifact in the folder, which holds its name and its hash."""
        files = self.folder / GradleArtifacts.ARTIFACTS
        return sorted(path.relative_to(files).as_posix() for path in files.rglob("*") if path.is_file())


if __name__ == "__main__":
    GradleArtifacts.main()
