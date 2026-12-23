import subprocess
from functools import cache

from haylen.core.repository import Repository


class TrackedFiles:
    """The files of the repository that the rule tests read: the tracked ones and the new ones that git does not ignore, so a file that a change adds counts before it is committed. A pattern of a folder that matches no file fails, since a rule that reads nothing finds nothing, while the repository may hold no file of a kind such as `*.ts`. A run of the tests lists each pattern once, since nothing changes the tree while they read it."""

    @staticmethod
    def names(*patterns: str) -> list[str]:
        return sorted({name for pattern in patterns or (".",) for name in TrackedFiles.listed(pattern)})

    @staticmethod
    @cache
    def listed(pattern: str) -> tuple[str, ...]:
        command = ["git", "ls-files", "--cached", "--others", "--exclude-standard", "--", pattern]
        found = subprocess.run(command, cwd=Repository.ROOT, capture_output=True, text=True, check=True).stdout.splitlines()
        names = tuple(name for name in found if (Repository.ROOT / name).is_file())
        assert names or pattern.startswith("*"), f'No file of the repository matches "{pattern}", so the rule that reads it checks nothing.'
        return names
