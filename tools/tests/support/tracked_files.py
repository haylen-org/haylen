import subprocess
from functools import cache

from haylen.core.repository import Repository


class TrackedFiles:
    """The files of the repository that the rule tests read: the tracked ones and the new ones that git does not ignore, so a file that a change adds counts before it is committed. A run of the tests lists each set of patterns once, since nothing changes the tree while they read it."""

    @staticmethod
    def names(*patterns: str) -> list[str]:
        return list(TrackedFiles.listed(patterns))

    @staticmethod
    @cache
    def listed(patterns: tuple[str, ...]) -> tuple[str, ...]:
        command = ["git", "ls-files", "--cached", "--others", "--exclude-standard", "--", *patterns]
        found = subprocess.run(command, cwd=Repository.ROOT, capture_output=True, text=True, check=True).stdout.splitlines()
        return tuple(sorted(name for name in set(found) if (Repository.ROOT / name).is_file()))
