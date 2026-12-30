import re

from haylen.core.repository import Repository


class WorkflowsTest:
    """GitHub cancels a job that finds no free machine. A job that takes what another job built runs only when that one was not cancelled, so it never fails for a file that nobody made."""

    CONDITION = re.compile(r"^    if: .*!failure\(\).*$", re.MULTILINE)
    GUARD = "!contains(needs.*.result, 'cancelled')"

    def test_no_job_runs_without_the_build_that_it_takes(self):
        conditions = []
        for path in sorted((Repository.ROOT / ".github/workflows").glob("*.yml")):
            conditions += [(path.name, condition) for condition in self.CONDITION.findall(path.read_text(encoding="utf-8"))]

        assert conditions, "The scan finds no job that waits for another one."
        assert [f"{name}: {condition.strip()}" for name, condition in conditions if self.GUARD not in condition] == []
