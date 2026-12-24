import os
import subprocess

import pytest

from haylen.core.repository import Repository


class LauncherTest:
    """The launcher `haylen` only runs the package of the tooling through uv, from any folder and through a link, and says what to install when uv is missing."""

    @pytest.mark.skipif(os.name == "nt", reason="The shell launcher runs on macOS and Linux.")
    def test_the_launcher_runs_the_tooling_from_any_folder_and_through_a_link(self, tmp_path):
        link = tmp_path / "haylen"
        link.symlink_to(Repository.ROOT / "haylen")
        for command in (Repository.ROOT / "haylen", link):
            result = subprocess.run([str(command), "--version"], cwd=tmp_path, capture_output=True, text=True, check=False)
            assert result.returncode == 0, result.stderr
            assert result.stdout.strip() == f"Haylen {Repository.engine_version()}"

    @pytest.mark.skipif(os.name == "nt", reason="The shell launcher runs on macOS and Linux.")
    def test_the_launcher_says_what_to_install_without_uv(self, tmp_path):
        result = subprocess.run([str(Repository.ROOT / "haylen"), "--help"], cwd=tmp_path, capture_output=True, text=True, env={"PATH": "/usr/bin:/bin"}, check=False)
        assert result.returncode == 1
        assert 'The command "uv" was not found.' in result.stderr
