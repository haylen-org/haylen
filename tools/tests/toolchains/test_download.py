import hashlib
import io
import os
import tarfile
import zipfile
from pathlib import Path

import pytest

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.toolchains.download import Download
from tests.support.recorded_commands import RecordedCommands


class DownloadTest:
    """The download of a pinned archive, which the tests serve from a file of this machine."""

    @staticmethod
    def pack(folder: Path) -> Path:
        archive = folder / "tool.tar.xz"
        with tarfile.open(archive, "w:xz") as package:
            program = tarfile.TarInfo("tool-1.0/tool")
            program.size = len(b"program")
            package.addfile(program, io.BytesIO(b"program"))
        return archive

    def test_a_pinned_tar_unpacks_into_its_folder_with_a_runnable_program(self, tmp_path):
        archive = DownloadTest.pack(tmp_path)
        folder = tmp_path / "tools" / "tool"

        Download.archive(archive.as_uri(), hashlib.sha256(archive.read_bytes()).hexdigest(), folder, folder / "tool", "tool-1.0", RecordedCommands(tmp_path).context.terminal)

        assert (folder / "tool").read_bytes() == b"program"
        assert os.access(folder / "tool", os.X_OK)
        assert list(folder.parent.iterdir()) == [folder], "The archive and the folder that it unpacked into are gone."

    def test_an_archive_that_does_not_match_its_pin_leaves_nothing(self, tmp_path):
        archive = DownloadTest.pack(tmp_path)
        folder = tmp_path / "tools" / "tool"

        with pytest.raises(MissingToolchainError, match="does not match its pinned SHA-256"):
            Download.archive(archive.as_uri(), "0" * 64, folder, folder / "tool", "tool-1.0", RecordedCommands(tmp_path).context.terminal)
        assert list(folder.parent.iterdir()) == []

    def test_a_package_of_nuget_unpacks_as_the_zip_that_it_is(self, tmp_path):
        archive = tmp_path / "library.nupkg"
        with zipfile.ZipFile(archive, "w") as package:
            package.writestr("bin/library.dll", b"library")
        folder = tmp_path / "tools" / "library"

        Download.archive(archive.as_uri(), hashlib.sha256(archive.read_bytes()).hexdigest(), folder, folder / "bin" / "library.dll", "", RecordedCommands(tmp_path).context.terminal, runnable=False)

        assert (folder / "bin" / "library.dll").read_bytes() == b"library"
