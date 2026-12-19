import functools
from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.engine.coverage import Coverage
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.llvm import Llvm
from tests.support.recorded_commands import RecordedCommands


class CoverageTest:
    @staticmethod
    def record(recorded: RecordedCommands, command: list, **options: object) -> None:
        """Records a command, and the run of the tests writes a profile, as the instrumented tests do."""
        recorded.run(command, **options)
        if str(command[0]) == "ctest":
            profiles = Path(command[2]) / "coverage"
            profiles.mkdir(parents=True, exist_ok=True)
            (profiles / "haylen-1.profraw").write_bytes(b"")

    def test_the_report_sums_both_test_programs(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path)
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        monkeypatch.setattr(EngineTree, "ensure", lambda self, command, env=None: None)
        monkeypatch.setattr(EngineTree, "command", lambda self, configuration, *options: ["cmake", *options])
        monkeypatch.setattr(EngineTree, "build", lambda self, targets, configuration, *arguments: None)
        monkeypatch.setattr(Llvm, "tool", staticmethod(lambda name, context: Path(name)))
        monkeypatch.setattr(type(BuildTools.CTEST), "require", lambda self: Path(self.name))
        recorded = RecordedCommands(tmp_path)
        monkeypatch.setattr(recorded.context.process, "run", functools.partial(CoverageTest.record, recorded))
        Coverage(recorded.context).run(None)
        folder = tmp_path / "coverage" / "bin"
        programs = [str(folder / "haylen-tests"), "-object", str(folder / "haylen-lua-tests")]
        assert [[str(part) for part in command[2:5]] for command in recorded.commands if command[0] == "llvm-cov"] == [programs, programs]

    def test_coverage_stops_on_windows_whose_builds_compile_with_msvc(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "windows"))
        recorded = RecordedCommands(tmp_path)
        with pytest.raises(MissingToolchainError, match="Measure coverage on macOS or Linux"):
            Coverage(recorded.context).run(None)
        assert recorded.commands == []
