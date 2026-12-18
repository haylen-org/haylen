import re

from haylen.core.repository import Repository


class CiJobsTest:
    """Every job of CI ends within a bound of its own, so a step that hangs fails its job in minutes instead of holding a runner until the limit of six hours of GitHub, and a run of the Linux scope takes no runner of macOS or Windows."""

    WORKFLOW = Repository.ROOT / ".github" / "workflows" / "ci.yml"
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    FIELD = re.compile(r"^    (?P<field>if|runs-on|timeout-minutes): (?P<value>.+)$")
    SYSTEMS = re.compile(r"^        system: (?P<value>.+)$")
    FULL_SCOPE = "github.event_name == 'workflow_dispatch' && inputs.scope == 'full'"
    # The jobs that only a Mac of the project runs, such as the CarPlay UI tests, which run only while the repository variable names its runner.
    MAC_SCOPE = FULL_SCOPE + " && vars.HAYLEN_MAC_RUNNER != ''"
    MAC_RUNNER = "${{ vars.HAYLEN_MAC_RUNNER }}"
    LINUX_RUNNER = "ubuntu-latest"
    # The automatic run of the test project in the desktop player on Metal, which draws through a real GPU device where the headless player of the "test-project" jobs draws through the null one.
    METAL_RUN = "--graphics-api metal -- --run-all"

    @staticmethod
    def read_jobs() -> dict[str, dict[str, str]]:
        jobs: dict[str, dict[str, str]] = {}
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
                jobs[job] = {}
                continue
            field = CiJobsTest.FIELD.match(line) or CiJobsTest.SYSTEMS.match(line)
            if field and job:
                name = field.groupdict().get("field", "system")
                jobs[job][name] = field["value"]
        return jobs

    @staticmethod
    def read_job_texts() -> dict[str, str]:
        texts: dict[str, list[str]] = {}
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
                texts[job] = []
                continue
            if job:
                texts[job].append(line)
        return {job: "\n".join(lines) for job, lines in texts.items()}

    def test_every_job_ends_within_a_bound_below_the_limit_of_github(self):
        jobs = CiJobsTest.read_jobs()

        assert jobs, "The workflow of CI holds no jobs."
        unbounded = [job for job, fields in jobs.items() if "timeout-minutes" not in fields]
        assert not unbounded, f"These jobs of CI have no timeout-minutes: {', '.join(unbounded)}."
        too_long = [job for job, fields in jobs.items() if int(fields.get("timeout-minutes", "0")) >= 360]
        assert not too_long, f"These jobs of CI have a bound that reaches the limit of six hours of GitHub: {', '.join(too_long)}."

    def test_the_linux_scope_runs_every_linux_job_and_no_other(self):
        jobs = CiJobsTest.read_jobs()

        outside_linux = [job for job, fields in jobs.items() if "system" not in fields and fields["runs-on"] != CiJobsTest.LINUX_RUNNER]
        unscoped = [job for job in outside_linux if jobs[job].get("if") not in (CiJobsTest.FULL_SCOPE, CiJobsTest.MAC_SCOPE)]
        assert not unscoped, f"These jobs of CI run on macOS or Windows in a run of the Linux scope: {', '.join(unscoped)}."

        linux = [job for job, fields in jobs.items() if fields["runs-on"] == CiJobsTest.LINUX_RUNNER]
        scoped = [job for job in linux if "inputs.scope" in jobs[job].get("if", "")]
        assert not scoped, f"These Linux jobs of CI leave out the runs of the Linux scope: {', '.join(scoped)}."

        by_system = [fields["system"] for fields in jobs.values() if "system" in fields]
        assert by_system, "The workflow of CI holds no job that runs on each system."
        for systems in by_system:
            assert "inputs.scope == 'linux' && '[\"Linux\"]'" in systems, f"The systems {systems} of a job of CI run more than Linux in a run of the Linux scope."

    def test_a_job_of_the_mac_of_the_project_alone_runs_only_while_the_variable_names_its_runner(self):
        jobs = CiJobsTest.read_jobs()

        mac_only = [job for job, fields in jobs.items() if fields["runs-on"] == CiJobsTest.MAC_RUNNER]
        assert mac_only, "The workflow of CI holds no job that runs only on the Mac of the project."
        unguarded = [job for job in mac_only if jobs[job].get("if") != CiJobsTest.MAC_SCOPE]
        assert not unguarded, f"These jobs of CI run on the Mac of the project alone without the condition that the variable HAYLEN_MAC_RUNNER names a runner: {', '.join(unguarded)}."
        guarded = [job for job, fields in jobs.items() if fields.get("if") == CiJobsTest.MAC_SCOPE and fields["runs-on"] != CiJobsTest.MAC_RUNNER]
        assert not guarded, f"These jobs of CI wait for the Mac of the project but run elsewhere: {', '.join(guarded)}."

    def test_the_full_matrix_plays_the_test_project_on_metal(self):
        jobs = CiJobsTest.read_jobs()
        texts = CiJobsTest.read_job_texts()

        players = [job for job, text in texts.items() if CiJobsTest.METAL_RUN in text]
        assert players, "No job of CI plays the test project on Metal, so a defect that only a real GPU device shows passes the full matrix."
        unscoped = [job for job in players if jobs[job].get("if") != CiJobsTest.FULL_SCOPE]
        assert not unscoped, f"These jobs of CI play the test project on Metal outside the full matrix: {', '.join(unscoped)}."
