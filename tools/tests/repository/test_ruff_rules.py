import io
import re
import tokenize
import tomllib

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class RuffRulesTest:
    """Ruff lints and formats every Python file of the repository with the rules that `pyproject.toml` selects, and nothing silences a rule: the settings ignore no rule and leave no file out, and no file carries a comment that turns a rule or the formatter off."""

    # The settings that would leave a rule or a file out of Ruff.
    SILENCING_SETTINGS = ("include", "exclude", "extend-exclude", "ignore", "extend-ignore", "per-file-ignores", "extend-per-file-ignores", "unfixable", "extend-unfixable")
    SILENCING_COMMENT = re.compile(r".*#\s*(noqa\b|ruff\s*:\s*noqa|fmt\s*:\s*(off|skip)|type\s*:\s*ignore)", re.IGNORECASE)

    @staticmethod
    def silenced_lines(text: str) -> list[int]:
        """Returns the lines of a Python source whose comments turn a rule or the formatter off."""
        comments = [token for token in tokenize.generate_tokens(io.StringIO(text).readline) if token.type == tokenize.COMMENT]
        return [token.start[0] for token in comments if RuffRulesTest.SILENCING_COMMENT.match(token.string)]

    def test_the_settings_ignore_no_rule_and_leave_no_file_out(self):
        settings = tomllib.loads((Repository.ROOT / "pyproject.toml").read_text(encoding="utf-8"))["tool"]["ruff"]
        found = [f"tool.ruff.{key}" for key in RuffRulesTest.SILENCING_SETTINGS if key in settings]
        found += [f"tool.ruff.lint.{key}" for key in RuffRulesTest.SILENCING_SETTINGS if key in settings.get("lint", {})]
        assert found == []

    def test_no_python_file_turns_a_rule_off(self):
        found = []
        for name in TrackedFiles.names("*.py"):
            found += [f"{name}:{line}" for line in RuffRulesTest.silenced_lines((Repository.ROOT / name).read_text(encoding="utf-8"))]
        assert found == []

    def test_the_comments_that_silence_a_rule_are_found(self):
        source = "import os  # noqa: F401\nvalue = 1  # ruff: noqa\n# fmt: off\ncount = 2  # type: ignore\nkept = 3  # A comment that names no rule.\n"
        assert RuffRulesTest.silenced_lines(source) == [1, 2, 3, 4]
