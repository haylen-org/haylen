import functools
from pathlib import Path

from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.engine.coverage import Coverage
from haylen.engine.engine_tree import EngineTree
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

    def test_the_report_reads_the_tests_by_the_name_of_their_executable_on_this_machine(self, tmp_path, monkeypatch):
        for system, suffix in (("windows", ".exe"), ("linux", "")):
            monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / system)
            monkeypatch.setattr(Host, "system", staticmethod(lambda system=system: system))
            monkeypatch.setattr(EngineTree, "ensure", lambda self, command, env=None: None)
            monkeypatch.setattr(EngineTree, "command", lambda self, configuration, *options: ["cmake", *options])
            monkeypatch.setattr(EngineTree, "build", lambda self, targets, configuration, *arguments: None)
            monkeypatch.setattr(Llvm, "tool", staticmethod(lambda name, context: Path(name)))
            monkeypatch.setattr(type(BuildTools.CTEST), "require", lambda self: Path(self.name))
            recorded = RecordedCommands(tmp_path)
            monkeypatch.setattr(recorded.context.process, "run", functools.partial(CoverageTest.record, recorded))
            Coverage(recorded.context).run(None)
            folder = tmp_path / system / "coverage" / "bin"
            programs = [str(folder / f"haylen-tests{suffix}"), "-object", str(folder / f"haylen-lua-tests{suffix}")]
            assert [[str(part) for part in command[2:5]] for command in recorded.commands if command[0] == "llvm-cov"] == [programs, programs]
