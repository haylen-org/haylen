import os
from pathlib import Path

import pytest

from haylen.core.errors.invalid_commit_message_error import InvalidCommitMessageError
from haylen.engine.commit_hook import CommitHook
from haylen.engine.commit_messages import CommitMessages
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class CommitMessagesTest:
    """Commit messages are one short lowercase sentence after a type prefix, which the hook "commit-msg" checks for each new commit and continuous integration for the commits of a push."""

    @pytest.mark.parametrize("message", ["feature: add scene loading lifecycle", "fix: read the glTF accessors of a file as read errors\n", "docs: record 3d stage hooks"])
    def test_a_message_of_one_lowercase_sentence_after_a_type_prefix_passes(self, message: str):
        assert CommitMessages.problem(message) is None

    @pytest.mark.parametrize(
        ("message", "problem"),
        [
            ("", "is empty"),
            ("Add scene loading", "does not start with a type prefix"),
            ("feature: Add scene loading", "does not start with a type prefix"),
            ("feat: add scene loading", "does not start with a type prefix"),
            ("feature:add scene loading", "does not start with a type prefix"),
            ("feature: add scene loading\n\nThe body of the commit.", "has more than one line"),
            ("feature: add scene loading\n\nCo-Authored-By: Someone <someone@example.com>", "has more than one line"),
        ],
    )
    def test_a_message_that_breaks_the_rule_says_what_is_wrong(self, message: str, problem: str):
        assert problem in (CommitMessages.problem(message) or "")

    def test_the_hook_checks_the_message_without_the_comments_and_the_diff_of_a_verbose_commit(self, tmp_path: Path):
        messages = CommitMessages(ToolingFixture(tmp_path).context)
        message = tmp_path / "COMMIT_EDITMSG"
        message.write_text(
            "feature: add scene loading lifecycle\n\n# Please enter the commit message for your changes.\n# ------------------------ >8 ------------------------\ndiff --git a/file b/file\n",
            encoding="utf-8",
        )
        assert messages.check_file(message) == {"message": "feature: add scene loading lifecycle"}

        message.write_text("Add scene loading lifecycle\n# Please enter the commit message for your changes.\n", encoding="utf-8")
        with pytest.raises(InvalidCommitMessageError, match='The commit message "Add scene loading lifecycle" does not start with a type prefix'):
            messages.check_file(message)

    def test_a_range_names_every_commit_whose_message_breaks_the_rule(self, tmp_path: Path):
        listing = f"abc1234{CommitMessages.FIELD}fix: keep the order\n{CommitMessages.RECORD}\ndef5678{CommitMessages.FIELD}Fix the order\n\nWith a body.\n{CommitMessages.RECORD}\n"
        recorded = RecordedCommands(tmp_path, answer=lambda command: listing)
        with pytest.raises(InvalidCommitMessageError) as raised:
            CommitMessages(recorded.context).check_range("origin/main..HEAD")
        assert raised.value.message.startswith('The message of the commit def5678, "Fix the order\n\nWith a body.", has more than one line.')
        assert "abc1234" not in raised.value.message
        assert recorded.commands[0][-2:] == ["origin/main..HEAD", "--"]

    def test_the_hook_installs_once_and_keeps_a_different_hook_of_the_checkout(self, tmp_path: Path):
        hooks = tmp_path / "hooks"
        recorded = RecordedCommands(tmp_path, answer=lambda command: f"{hooks}\n")
        hook = CommitHook(recorded.context)

        assert hook.install() == hooks / CommitHook.NAME
        assert (hooks / CommitHook.NAME).read_text(encoding="utf-8") == CommitHook.SCRIPT
        if os.name == "posix":
            assert (hooks / CommitHook.NAME).stat().st_mode & 0o111
        assert hook.install() == hooks / CommitHook.NAME

        (hooks / CommitHook.NAME).write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
        assert hook.install() is None
        assert (hooks / CommitHook.NAME).read_text(encoding="utf-8") == "#!/bin/sh\nexit 0\n"
        assert "already has the hook" in recorded.output.getvalue()
