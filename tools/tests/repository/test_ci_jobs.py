import re
import textwrap
from dataclasses import dataclass
from pathlib import Path

from haylen.core.repository import Repository


class CiJobsTest:
    """Every job of CI ends within a bound of its own, so a step that hangs fails its job in minutes instead of holding a runner until the limit of six hours of GitHub, a run of the Linux scope takes no runner of macOS or Windows, and every step does one thing, since GitHub refuses to start a workflow with a step that runs nothing or runs two things."""

    WORKFLOW = Repository.ROOT / ".github" / "workflows" / "ci.yml"
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    FIELD = re.compile(r"^    (?P<field>if|runs-on|timeout-minutes): (?P<value>.+)$")
    SYSTEMS = re.compile(r"^        system: (?P<value>.+)$")
    FULL_SCOPE = "github.event_name == 'workflow_dispatch' && inputs.scope == 'full'"
    # The jobs that only the one runner of the Mac of the project that holds the permissions of the CarPlay UI tests runs, which run only while the repository variable names the Mac of the project.
    MAC_SCOPE = FULL_SCOPE + " && vars.HAYLEN_MAC_RUNNER != ''"
    CARPLAY_RUNNER = "haylen-carplay"
    LINUX_RUNNER = "ubuntu-latest"
    # The automatic run of the test project in the desktop player on Metal, which draws through a real GPU device where the headless player of the "test-project" jobs draws through the null one.
    METAL_RUN = "--graphics-api metal -- --run-all"
    GITHUB = Repository.ROOT / ".github"
    STEPS = re.compile(r"^(?P<indent> *)steps:$")
    KEY = re.compile(r"^(?:- )?(?P<key>[A-Za-z0-9_-]+):")
    STEP_NAME = re.compile(r"^(?:- )?name: (?P<name>.+)$")
    # The keys of a step that say what it does, of which every step holds exactly one.
    ACTIONS = ("run", "uses")

    @dataclass
    class Step:
        job: str | None
        line: int
        name: str | None = None
        actions: int = 0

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

    @staticmethod
    def steps_without_one_action(path: Path, text: str) -> list[str]:
        """The steps of a workflow or an action that hold no "run" and no "uses", or more than one of them, each named by its file, its job and its name."""
        wrong: list[str] = []
        shown = path.relative_to(Repository.ROOT)
        inside_jobs = False
        job = None
        step_indent = None
        step: CiJobsTest.Step | None = None
        steps: list[CiJobsTest.Step] = []
        for number, line in enumerate(text.splitlines(), start=1):
            if line == "jobs:":
                inside_jobs = True
                continue
            started = CiJobsTest.JOB.match(line) if inside_jobs else None
            if started:
                job = started["job"]
                step_indent = None
                continue
            opened = CiJobsTest.STEPS.match(line)
            if opened:
                step_indent = len(opened["indent"]) + 2
                continue
            if step_indent is None or not line.strip() or line.lstrip().startswith("#"):
                continue
            indent = len(line) - len(line.lstrip())
            if indent < step_indent:
                step_indent = None
                continue
            content = line.strip()
            if indent == step_indent and content.startswith("- "):
                step = CiJobsTest.Step(job, number)
                steps.append(step)
            elif indent != step_indent + 2 or step is None:
                continue
            key = CiJobsTest.KEY.match(content)
            if key and key["key"] in CiJobsTest.ACTIONS:
                step.actions += 1
            named = CiJobsTest.STEP_NAME.match(content)
            if named:
                step.name = named["name"]

        for found in steps:
            if found.actions == 1:
                continue
            owner = f'the job "{found.job}"' if found.job else "the action"
            wrong.append(f'{shown}, {owner}, the step "{found.name}" at line {found.line}')
        return wrong

    def test_every_step_runs_one_command_or_uses_one_action(self):
        files = [CiJobsTest.WORKFLOW, *sorted(CiJobsTest.GITHUB.glob("actions/*/action.yml"))]

        wrong = [step for path in files for step in CiJobsTest.steps_without_one_action(path, path.read_text(encoding="utf-8"))]
        listed = "\n".join(wrong)
        assert not wrong, f'Each of these steps of CI needs exactly one "run" or "uses".\n{listed}'

    def test_finds_a_step_that_runs_nothing_and_a_step_that_runs_two_things(self):
        text = textwrap.dedent(
            """\
            jobs:
              macos-gpu:
                name: macOS GPU tests
                steps:
                  - name: GPU tests on Metal
                    if: runner.os == 'macOS'
                  - name: Print the crash reports
                    uses: ./.github/actions/crash-reports
                    run: haylen engine test --gpu
                  - name: Engine tests
                    env:
                      run: "1"
                    run: |
                      uses: none
                      haylen engine test
            """
        )

        wrong = CiJobsTest.steps_without_one_action(CiJobsTest.WORKFLOW, text)

        assert wrong == [
            '.github/workflows/ci.yml, the job "macos-gpu", the step "GPU tests on Metal" at line 5',
            '.github/workflows/ci.yml, the job "macos-gpu", the step "Print the crash reports" at line 7',
        ]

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

    def test_the_carplay_ui_tests_run_only_on_their_runner_while_the_variable_names_the_mac_of_the_project(self):
        jobs = CiJobsTest.read_jobs()

        carplay = [job for job, fields in jobs.items() if fields["runs-on"] == CiJobsTest.CARPLAY_RUNNER]
        assert carplay, f"The workflow of CI holds no job that runs on the runner with the label {CiJobsTest.CARPLAY_RUNNER}."
        unguarded = [job for job in carplay if jobs[job].get("if") != CiJobsTest.MAC_SCOPE]
        assert not unguarded, (
            f"These jobs of CI run on the runner with the label {CiJobsTest.CARPLAY_RUNNER} without the condition that the variable HAYLEN_MAC_RUNNER names the Mac of the project: {', '.join(unguarded)}."
        )
        guarded = [job for job, fields in jobs.items() if fields.get("if") == CiJobsTest.MAC_SCOPE and fields["runs-on"] != CiJobsTest.CARPLAY_RUNNER]
        assert not guarded, f"These jobs of CI wait for the Mac of the project but run elsewhere than on the runner with the label {CiJobsTest.CARPLAY_RUNNER}: {', '.join(guarded)}."

    def test_the_full_matrix_plays_the_test_project_on_metal(self):
        jobs = CiJobsTest.read_jobs()
        texts = CiJobsTest.read_job_texts()

        players = [job for job, text in texts.items() if CiJobsTest.METAL_RUN in text]
        assert players, "No job of CI plays the test project on Metal, so a defect that only a real GPU device shows passes the full matrix."
        unscoped = [job for job in players if jobs[job].get("if") != CiJobsTest.FULL_SCOPE]
        assert not unscoped, f"These jobs of CI play the test project on Metal outside the full matrix: {', '.join(unscoped)}."
