from pathlib import Path

from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext


class CommitHook:
    """The hook `commit-msg` of the checkout, which checks every new commit message with `haylen engine commits` before git records the commit. Git runs a hook from the root of the worktree of the commit, so one hook serves every worktree of the checkout."""

    NAME = "commit-msg"
    SCRIPT = '#!/bin/sh\n# Checks the message of every commit with the rule of the repository, as "haylen engine commits --install-hook" installs it.\nexec ./haylen engine commits --message "$1"\n'

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def install(self) -> Path | None:
        """Writes the hook into the folder of hooks that git names, and returns its path, or warns and returns None when the checkout already has a hook of its own there."""
        folder = Path(self.context.process.capture(["git", "rev-parse", "--path-format=absolute", "--git-path", "hooks"], cwd=Repository.ROOT).strip())
        hook = folder / CommitHook.NAME
        if hook.is_file() and hook.read_text(encoding="utf-8") == CommitHook.SCRIPT:
            return hook
        if hook.exists():
            self.context.terminal.warning(
                f'The checkout already has the hook `{hook}`, so the commit messages are not checked. Run "haylen engine commits --message <file>" from it, or delete it and install the hook again.'
            )
            return None
        folder.mkdir(parents=True, exist_ok=True)
        hook.write_text(CommitHook.SCRIPT, encoding="utf-8")
        hook.chmod(0o755)
        self.context.terminal.success(f"Installed the hook `{hook}`, which checks the message of every commit.")
        return hook
