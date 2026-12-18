import re
from pathlib import Path

from haylen.core.errors.invalid_commit_message_error import InvalidCommitMessageError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.tooling_context import ToolingContext


class CommitMessages:
    """Checks commit messages against the rule of the repository: one short lowercase sentence after a type prefix, such as "feature: add scene loading lifecycle", with no body and no trailer. The hook `commit-msg` that `engine commits --install-hook` installs checks each new message, and continuous integration checks the commits of a push."""

    TYPES = ("feature", "fix", "refactor", "perf", "test", "docs", "build", "chore")
    SUBJECT = re.compile(rf"(?:{'|'.join(TYPES)}): [a-z0-9]")
    EXAMPLE = "feature: add scene loading lifecycle"
    # The line of "git commit --verbose" under which git leaves the diff of the commit out of the message.
    SCISSORS = "------------------------ >8 ------------------------"
    # The separators of the fields and the records of the listing of a range.
    FIELD = "\x1f"
    RECORD = "\x1e"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def problem(message: str) -> str | None:
        """The sentence that says what is wrong with a message, or None for a message that follows the rule."""
        lines = message.strip("\n").split("\n")
        if not lines[0]:
            return "is empty. Write one short lowercase sentence after a type prefix."
        if len(lines) > 1:
            return 'has more than one line. Keep it to one line, with no body and no trailer, such as "Co-Authored-By".'
        if not CommitMessages.SUBJECT.match(lines[0]):
            types = ", ".join(f'"{name}: "' for name in CommitMessages.TYPES)
            return f'does not start with a type prefix and a lowercase sentence. Start it with one of {types}, such as "{CommitMessages.EXAMPLE}".'
        return None

    def check_file(self, path: Path) -> dict[str, object]:
        """Checks the message that git hands the hook `commit-msg`, without the comments and the diff of a verbose commit, which git strips from the message after the hook."""
        if not path.is_file():
            raise InvalidOptionError(f"The message file `{path}` does not exist. Name the file that git hands the hook.")
        text = path.read_text(encoding="utf-8")
        lines = text.split("\n")
        cut = next((index for index, line in enumerate(lines) if line[2:] == CommitMessages.SCISSORS), len(lines))
        message = self.context.process.capture(["git", "stripspace", "--strip-comments"], text="\n".join(lines[:cut]))
        problem = CommitMessages.problem(message)
        if problem is not None:
            raise InvalidCommitMessageError(f'The commit message "{message.strip()}" {problem}')
        self.context.terminal.success("The commit message follows the rule of the repository.")
        return {"message": message.strip()}

    def check_range(self, revisions: str) -> dict[str, object]:
        """Checks the message of every commit of a range of git, such as the commits of a push."""
        listing = self.context.process.capture(["git", "log", f"--format=%h{CommitMessages.FIELD}%B{CommitMessages.RECORD}", revisions, "--"])
        records = [record.strip("\n") for record in listing.split(CommitMessages.RECORD) if record.strip("\n")]
        commits = [record.split(CommitMessages.FIELD, 1) for record in records]
        failures = []
        for commit, message in commits:
            problem = CommitMessages.problem(message)
            if problem is not None:
                failures.append(f'The message of the commit {commit}, "{message.strip()}", {problem}')
        if failures:
            raise InvalidCommitMessageError("\n".join(failures))
        self.context.terminal.success(f'The messages of the {len(commits)} commits of "{revisions}" follow the rule of the repository.')
        return {"range": revisions, "commits": len(commits)}
