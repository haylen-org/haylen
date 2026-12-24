import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.core.repository import Repository


@pytest.mark.skipif(shutil.which("cmake") is None, reason="The script runs through CMake.")
class CopyReleaseTest:
    """The CMake script that copies the protected release of an app next to its binary."""

    SCRIPT = Repository.ENGINE / "cmake" / "haylen-copy-release.cmake"

    @staticmethod
    def copy(source: Path, destination: Path) -> dict[str, str]:
        subprocess.run(["cmake", f"-DSOURCE={source}", f"-DDESTINATION={destination}", "-P", CopyReleaseTest.SCRIPT], check=True, capture_output=True)
        return {path.name: path.read_text(encoding="utf-8") for path in destination.iterdir()}

    def test_the_copy_follows_the_release_and_stays_while_the_release_does(self, tmp_path: Path):
        release = tmp_path / "release"
        release.mkdir()
        first = {"app.hmanifest": "app 1", "content.hmanifest": "content 1", "aa.hpak": "shard a"}
        for name, text in first.items():
            (release / name).write_text(text, encoding="utf-8")
        content = tmp_path / "bin" / "app"
        assert CopyReleaseTest.copy(release, content) == first

        # The copy that is there stays, which a change to one of its shards shows.
        (content / "aa.hpak").write_text("kept", encoding="utf-8")
        assert CopyReleaseTest.copy(release, content)["aa.hpak"] == "kept"

        (release / "content.hmanifest").write_text("content 2", encoding="utf-8")
        assert CopyReleaseTest.copy(release, content) == {**first, "content.hmanifest": "content 2"}
        (release / "aa.hpak").rename(release / "bb.hpak")
        assert sorted(CopyReleaseTest.copy(release, content)) == ["app.hmanifest", "bb.hpak", "content.hmanifest"]
