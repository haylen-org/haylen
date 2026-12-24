import pytest

from haylen.cli.application import Application
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.engine.gcc_check import GccCheck
from tests.support.recorded_commands import RecordedCommands


class EngineBuildCommandTest:
    """The command `haylen engine build` with `--compiler gcc` runs the check of GCC alone, in the configuration it names."""

    @staticmethod
    def run(tmp_path, *words: str) -> RecordedCommands:
        parser, commands = Application.parser()
        arguments = parser.parse_args(["engine", "build", *words])
        recorded = RecordedCommands(tmp_path)
        commands[arguments.command_path].run(arguments, CommandSession(recorded.context, False))
        return recorded

    def test_the_compiler_option_runs_the_check_of_gcc_alone(self, tmp_path, monkeypatch):
        called = []
        monkeypatch.setattr(GccCheck, "run", lambda self, configuration: called.append(configuration) or {})
        EngineBuildCommandTest.run(tmp_path, "--compiler", "gcc")
        EngineBuildCommandTest.run(tmp_path, "--compiler", "gcc", "--config", "Release")
        assert called == ["Debug", "Release"]
        with pytest.raises(InvalidOptionError, match='The option "--compiler" compiles every target of the engine of this machine with another compiler'):
            EngineBuildCommandTest.run(tmp_path, "--compiler", "gcc", "--sanitizer", "address")
