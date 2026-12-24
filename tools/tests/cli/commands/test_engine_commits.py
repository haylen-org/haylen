from pathlib import Path

import pytest

from haylen.cli.application import Application
from haylen.cli.command_session import CommandSession
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.engine.commit_hook import CommitHook
from tests.support.recorded_commands import RecordedCommands


class EngineCommitsCommandTest:
    """The command `haylen engine commits` installs the hook `commit-msg` only when `--install-hook` asks for it, and takes one source of messages at a time."""

    @staticmethod
    def parse(*words: str):
        parser, commands = Application.parser()
        arguments = parser.parse_args(["engine", "commits", *words])
        return arguments, commands[arguments.command_path]

    def test_the_hook_installs_only_on_request(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(CommitHook, "install", lambda self: tmp_path / CommitHook.NAME)
        arguments, command = EngineCommitsCommandTest.parse("--install-hook")
        recorded = RecordedCommands(tmp_path)
        assert command.run(arguments, CommandSession(recorded.context, False)) == {"hook": str(tmp_path / CommitHook.NAME)}

    def test_a_range_and_a_message_file_exclude_each_other(self):
        with pytest.raises(InvalidOptionError):
            EngineCommitsCommandTest.parse("HEAD~1..HEAD", "--message", "message.txt")
