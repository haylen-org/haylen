import functools
import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.core.process import Process
from haylen.toolchains.path_tool import PathTool
from tests.support.tooling_fixture import ToolingFixture


class PathToolTest:
    TOOL = PathTool("cmake", "Install CMake.")
    FOUND = Path("/opt/cmake/bin/cmake")

    @staticmethod
    def run(outcome: object, command: list, **options: object) -> subprocess.CompletedProcess:
        if isinstance(outcome, BaseException):
            raise outcome
        return outcome

    @staticmethod
    def process(folder: Path) -> Process:
        return ToolingFixture(folder).context.process

    @staticmethod
    def answer(monkeypatch: pytest.MonkeyPatch, outcome: object) -> None:
        """Puts the tool on the path and answers its `--version` with a completed process, or raises the error that `outcome` holds."""
        monkeypatch.setattr(shutil, "which", lambda name: str(PathToolTest.FOUND))
        monkeypatch.setattr(subprocess, "run", functools.partial(PathToolTest.run, outcome))

    def test_reads_the_version_from_the_first_line_that_the_tool_prints(self, monkeypatch, tmp_path):
        PathToolTest.answer(monkeypatch, subprocess.CompletedProcess([], 0, b"cmake version 4.4.0\n\nCMake suite maintained by Kitware.\n", b""))

        status = PathToolTest.TOOL.status(PathToolTest.process(tmp_path))

        assert (status.version, status.path, status.problem) == ("cmake version 4.4.0", PathToolTest.FOUND, None)

    def test_a_tool_that_does_not_answer_in_time_is_reported_with_the_bound(self, monkeypatch, tmp_path):
        PathToolTest.answer(monkeypatch, subprocess.TimeoutExpired(["cmake", "--version"], PathTool.VERSION_SECONDS))

        status = PathToolTest.TOOL.status(PathToolTest.process(tmp_path))

        assert status.problem == f'The command "cmake" did not end within {PathTool.VERSION_SECONDS} seconds, so it was stopped.'

    def test_a_tool_that_does_not_start_is_reported_with_the_reason_of_the_system(self, monkeypatch, tmp_path):
        PathToolTest.answer(monkeypatch, PermissionError(13, "Access is denied"))

        status = PathToolTest.TOOL.status(PathToolTest.process(tmp_path))

        assert status.problem == 'The command "cmake" does not start, and the system says "Access is denied".'
