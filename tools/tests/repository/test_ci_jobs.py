import re

from haylen.core.repository import Repository


class CiJobsTest:
    """Every job of CI ends within a bound of its own, so a step that hangs fails its job in minutes instead of holding a runner until the limit of six hours of GitHub."""

    WORKFLOW = Repository.ROOT / ".github" / "workflows" / "ci.yml"
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    TIMEOUT = re.compile(r"^    timeout-minutes: (?P<minutes>\d+)$")

    @staticmethod
    def read_bounds() -> dict[str, int | None]:
        bounds: dict[str, int | None] = {}
        inside_jobs = False
        job = None
        for line in CiJobsTest.WORKFLOW.read_text(encoding="utf-8").splitlines():
            if line == "jobs:":
                inside_jobs = True
                continue
            if not inside_jobs:
                continue
            started = CiJobsTest.JOB.match(line)
            if started:
                job = started["job"]
                bounds[job] = None
                continue
            timeout = CiJobsTest.TIMEOUT.match(line)
            if timeout and job:
                bounds[job] = int(timeout["minutes"])
        return bounds

    def test_every_job_ends_within_a_bound_below_the_limit_of_github(self):
        bounds = CiJobsTest.read_bounds()

        assert bounds, "The workflow of CI holds no jobs."
        unbounded = [job for job, minutes in bounds.items() if minutes is None]
        assert not unbounded, f"These jobs of CI have no timeout-minutes: {', '.join(unbounded)}."
        too_long = [job for job, minutes in bounds.items() if minutes is not None and minutes >= 360]
        assert not too_long, f"These jobs of CI have a bound that reaches the limit of six hours of GitHub: {', '.join(too_long)}."
