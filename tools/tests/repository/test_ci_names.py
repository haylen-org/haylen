import re
from pathlib import Path

from haylen.core.repository import Repository


class CiNamesTest:
    """Every job and step of CI has a short name that is a fixed string, so a skipped job never shows an expression, and every job of a platform follows the pattern of its platform and kind."""

    GITHUB = Repository.ROOT / ".github"
    WORKFLOWS = sorted(GITHUB.glob("workflows/*.yml"))
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    JOB_NAME = re.compile(r"^    name: (?P<name>.+)$")
    STEPS = re.compile(r"^(?P<indent> *)steps:$")
    PLATFORM_JOB = re.compile(r"^(linux|windows|macos|web|android|apple|apple-simulator|carplay)-(sdk|tests|apps|gpu|ui)$")
    ENGINE_JOBS = ("plan", "format", "sanitizers", "gcc", "test-project", "fuzz", "port")
    # The job of the workflow "Device tests", which calls the workflow of CI with its suite.
    CALLER_JOBS = ("devices",)
    EXPRESSION = "${{"

    @staticmethod
    def files() -> list[Path]:
        return [*CiNamesTest.WORKFLOWS, *sorted(CiNamesTest.GITHUB.glob("actions/*/action.yml"))]

    @staticmethod
    def read_jobs() -> dict[str, str | None]:
        jobs: dict[str, str | None] = {}
        for workflow in CiNamesTest.WORKFLOWS:
            jobs.update(CiNamesTest.read_workflow_jobs(workflow))
        return jobs

    @staticmethod
    def read_workflow_jobs(workflow: Path) -> dict[str, str | None]:
        jobs: dict[str, str | None] = {}
        inside_jobs = False
        job = None
        for line in workflow.read_text(encoding="utf-8").splitlines():
            if line == "jobs:":
                inside_jobs = True
                continue
            if not inside_jobs:
                continue
            started = CiNamesTest.JOB.match(line)
            if started:
                job = started["job"]
                jobs[job] = None
                continue
            named = CiNamesTest.JOB_NAME.match(line)
            if named and job:
                jobs[job] = named["name"]
        return jobs

    @staticmethod
    def unnamed_steps(path: Path) -> list[str]:
        unnamed: list[str] = []
        step_indent = None
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            steps = CiNamesTest.STEPS.match(line)
            if steps:
                step_indent = len(steps["indent"]) + 2
                continue
            if step_indent is None or not line.strip() or line.lstrip().startswith("#"):
                continue
            indent = len(line) - len(line.lstrip())
            if indent < step_indent:
                step_indent = None
                continue
            if indent != step_indent or not line.lstrip().startswith("- "):
                continue
            item = line.strip()
            if not item.startswith("- name: ") or CiNamesTest.EXPRESSION in item:
                unnamed.append(f"{path.relative_to(Repository.ROOT)}:{number}")
        return unnamed

    def test_every_job_has_a_fixed_name(self):
        jobs = CiNamesTest.read_jobs()

        assert jobs, "The workflow of CI holds no jobs."
        unnamed = [job for job, name in jobs.items() if not name or CiNamesTest.EXPRESSION in name]
        assert not unnamed, f"These jobs of CI have no name or a name with an expression: {', '.join(unnamed)}."

    def test_every_step_has_a_fixed_name(self):
        unnamed = [step for path in CiNamesTest.files() for step in CiNamesTest.unnamed_steps(path)]

        assert not unnamed, f"These steps of CI have no name or a name with an expression, and start with another key: {', '.join(unnamed)}."

    def test_every_job_of_a_platform_follows_the_pattern_of_its_platform(self):
        jobs = CiNamesTest.read_jobs()

        outside = [job for job in jobs if job not in (*CiNamesTest.ENGINE_JOBS, *CiNamesTest.CALLER_JOBS) and not CiNamesTest.PLATFORM_JOB.match(job)]
        assert not outside, f"These jobs of CI are neither jobs of the engine nor named as <platform>-sdk, -tests, -apps, -gpu or -ui: {', '.join(outside)}."
