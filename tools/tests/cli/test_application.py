import json
import os
import re
import sys
from pathlib import Path

import pytest

from haylen.cli.application import Application
from haylen.cli.commands.plugin_list import PluginListCommand
from haylen.cli.terminated import Terminated
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.host import Host
from haylen.core.repository import Repository


class ApplicationTest:
    """The command line answers a command that it does not take, and a file that the system refuses, with a sentence or with one JSON document, and never with a usage text or a traceback."""

    @pytest.mark.parametrize(
        ("words", "sentence"),
        [
            (["nope"], 'There is no command "haylen nope". The commands are "'),
            (["app"], 'The command "haylen app" needs the name of one of its commands. Run "haylen app --help" to see what it takes.'),
            (["app", "new"], 'The command "haylen app new" needs "folder". Run "haylen app new --help" to see what it takes.'),
            (["app", "new", "x", "--kind", "rust"], 'The value "rust" is none that "--kind" takes. Use "lua" or "cpp".'),
            (["app", "new", "x", "--name"], 'The option "--name" needs a value after it.'),
            (["app", "zip", "--nope"], 'The command "haylen app zip" does not take "--nope". Run "haylen app zip --help" to see what it takes.'),
            (["--jobs", "0", "sdk", "list"], 'The value "0" of "--jobs" is no whole number of 1 or more.'),
        ],
    )
    def test_a_command_line_that_it_does_not_take_gets_a_sentence(self, words: list[str], sentence: str):
        with pytest.raises(InvalidOptionError, match=re.escape(sentence)):
            Application.parse(*Application.parser(), words)

    @pytest.mark.parametrize(("words", "status", "code"), [(["--json", "app", "nope"], 2, "invalidOption"), (["--json", "plugin", "list", "."], 1, "fileAccess")])
    def test_a_failure_under_json_prints_one_document(self, words: list[str], status: int, code: str, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, capsys: pytest.CaptureFixture[str]):
        def refused(*_: object) -> None:
            raise PermissionError(13, "Permission denied", "haylen.lock")

        monkeypatch.setattr(PluginListCommand, "run", refused)
        with pytest.raises(SystemExit) as ended:
            self.start(words, tmp_path, monkeypatch)
        assert ended.value.code == status
        printed = json.loads(capsys.readouterr().out)
        assert printed["ok"] is False
        assert printed["error"]["code"] == code

    @pytest.mark.parametrize(("system", "jobs"), [("linux", "-j3"), ("windows", None)])
    def test_the_make_of_openssl_takes_the_jobs_of_the_build(self, system: str, jobs: str | None, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(os, "environ", {"CMAKE_BUILD_PARALLEL_LEVEL": "64"})
        monkeypatch.setattr(Host, "system", lambda: system)
        monkeypatch.setattr(PluginListCommand, "run", lambda *_: {})
        self.start(["--jobs", "3", "--json", "plugin", "list", "."], tmp_path, monkeypatch)
        assert os.environ == ({"MAKEFLAGS": jobs} if jobs else {})

    def start(self, words: list[str], logs: Path, monkeypatch: pytest.MonkeyPatch) -> None:
        monkeypatch.setattr(Repository, "LOGS", logs)
        monkeypatch.setattr(Terminated, "install", lambda: None)
        monkeypatch.setattr(sys, "argv", ["haylen", *words])
        monkeypatch.setattr(sys.stdout, "reconfigure", lambda **_: None, raising=False)
        monkeypatch.setattr(sys.stderr, "reconfigure", lambda **_: None, raising=False)
        Application.main()
