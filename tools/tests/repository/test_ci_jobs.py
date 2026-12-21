import re
import textwrap
from dataclasses import dataclass
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository


class CiJobsTest:
    """Every job of CI ends within a bound of its own, so a step that hangs fails its job in minutes instead of holding a runner until the limit of six hours of GitHub, a push to main runs only the code checks and the engine, a run of the engine on one platform takes only the runners of that platform, the apps and devices run only in the workflows of their families, which run only by hand and hold their own jobs, and every step does one thing, since GitHub refuses to start a workflow with a step that runs nothing or runs two things."""

    WORKFLOWS = Repository.ROOT / ".github" / "workflows"
    WORKFLOW = WORKFLOWS / "ci.yml"
    # The workflows that a push to main starts, while the workflow of each family of devices starts only by hand.
    PUSHED = ("ci.yml", "code-checks.yml")
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    FIELD = re.compile(r"^    (?P<field>if|runs-on|timeout-minutes): (?P<value>.+)$")
    PLATFORM = re.compile(r"inputs\.platform == '(?P<platform>[a-z]+)'")
    OPTIONS = re.compile(r"^        options: \[(?P<options>[a-z, ]+)\]$", re.MULTILINE)
    # The runners of each kind, so a run of one platform takes no runner of another kind, such as the Macs, which every run shares.
    LINUX_RUNNER = "ubuntu-latest"
    WINDOWS_RUNNER = "windows-latest"
    MAC_RUNNER = "${{ github.event_name == 'workflow_dispatch' && vars.HAYLEN_MAC_RUNNER || 'xcode-27' }}"
    RUNNERS: ClassVar[dict[str, tuple[str, ...]]] = {"linux": (LINUX_RUNNER,), "windows": (WINDOWS_RUNNER,), "macos": (MAC_RUNNER,), "web": (LINUX_RUNNER,)}
    # The words of a job that tests an app, a sample or a device rather than the engine.
    APP_WORDS = (" app test ", " app check ", " app build ", " app package ", "samples/", "./.github/actions/carplay")
    # The jobs that only the one runner of the Mac of the project that holds the permissions of the CarPlay UI tests runs, which run only while the repository variable names the Mac of the project.
    MAC_VARIABLE = "vars.HAYLEN_MAC_RUNNER != ''"
    CARPLAY_RUNNER = "haylen-carplay"
    GITHUB = Repository.ROOT / ".github"
    DYNAMIC_RUNTIME = "--dynamic-runtime"
    BROWSERS = "web-browsers.yml"
    STEPS = re.compile(r"^(?P<indent> *)steps:$")
    KEY = re.compile(r"^(?:- )?(?P<key>[A-Za-z0-9_-]+):")
    STEP_NAME = re.compile(r"^(?:- )?name: (?P<name>.+)$")
    # The keys of a step that say what it does, of which every step holds exactly one.
    ACTIONS = ("run", "uses")
    ON = re.compile(r"^on:\n(?P<events>(?: .*\n)+)", re.MULTILINE)
    TRIGGER = re.compile(r"^  (?P<trigger>[a-z_]+):", re.MULTILINE)

    @dataclass
    class Step:
        job: str | None
        line: int
        name: str | None = None
        actions: int = 0

    @staticmethod
    def workflows() -> list[Path]:
        return sorted(CiJobsTest.WORKFLOWS.glob("*.yml"))

    @staticmethod
    def families() -> list[Path]:
        return [path for path in CiJobsTest.workflows() if path.name not in CiJobsTest.PUSHED]

    @staticmethod
    def read_jobs(path: Path) -> dict[str, dict[str, str]]:
        jobs: dict[str, dict[str, str]] = {}
        inside_jobs = False
        job = None
        for line in path.read_text(encoding="utf-8").splitlines():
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
            field = CiJobsTest.FIELD.match(line)
            if field and job:
                jobs[job][field["field"]] = field["value"]
        return jobs

    @staticmethod
    def read_job_texts(path: Path) -> dict[str, str]:
        texts: dict[str, list[str]] = {}
        inside_jobs = False
        job = None
        for line in path.read_text(encoding="utf-8").splitlines():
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
    def triggers(path: Path) -> list[str]:
        section = CiJobsTest.ON.search(path.read_text(encoding="utf-8"))
        assert section, f"The workflow {path.name} names no events that start it."
        return CiJobsTest.TRIGGER.findall(section["events"])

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
        files = [*sorted(CiJobsTest.WORKFLOWS.glob("*.yml")), *sorted(CiJobsTest.GITHUB.glob("actions/*/action.yml"))]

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
        jobs = {f"{path.name}, {job}": fields for path in CiJobsTest.workflows() for job, fields in CiJobsTest.read_jobs(path).items()}

        assert jobs, "The workflows of CI hold no jobs."
        unbounded = [job for job, fields in jobs.items() if "timeout-minutes" not in fields]
        assert not unbounded, f"These jobs of CI have no timeout-minutes: {'; '.join(unbounded)}."
        too_long = [job for job, fields in jobs.items() if int(fields.get("timeout-minutes", "0")) >= 360]
        assert not too_long, f"These jobs of CI have a bound that reaches the limit of six hours of GitHub: {'; '.join(too_long)}."

    def test_a_push_starts_only_the_code_checks_and_the_engine_and_every_workflow_starts_by_hand(self):
        workflows = CiJobsTest.workflows()

        pushed = [path.name for path in workflows if "push" in CiJobsTest.triggers(path)]
        assert tuple(pushed) == CiJobsTest.PUSHED, f"A push to main starts these workflows instead of the code checks and the engine: {', '.join(pushed)}."
        for path in workflows:
            if path.name in CiJobsTest.PUSHED:
                assert "    branches: [main]" in path.read_text(encoding="utf-8"), f"A push to a branch other than main starts {path.name}."
        manual = [path.name for path in workflows if "workflow_dispatch" not in CiJobsTest.triggers(path)]
        assert not manual, f"These workflows cannot start by hand: {', '.join(manual)}."
        scheduled = [path.name for path in workflows if "schedule" in CiJobsTest.triggers(path)]
        assert not scheduled, f"These workflows run on a schedule: {', '.join(scheduled)}."

    def test_each_platform_of_the_engine_takes_only_its_own_runners(self):
        jobs = CiJobsTest.read_jobs(CiJobsTest.WORKFLOW)
        platforms = CiJobsTest.OPTIONS.findall(CiJobsTest.WORKFLOW.read_text(encoding="utf-8"))[0].split(", ")

        assert platforms == ["all", *CiJobsTest.RUNNERS], f"The platforms of a run of the engine started by hand are {', '.join(platforms)}."
        for platform, runners in CiJobsTest.RUNNERS.items():
            chosen = [job for job, fields in jobs.items() if platform in CiJobsTest.PLATFORM.findall(fields["if"])]
            assert chosen, f'No job of the engine runs for the platform "{platform}".'
            elsewhere = [job for job in chosen if jobs[job]["runs-on"] not in runners]
            assert not elsewhere, f'These jobs of the engine take a runner of another platform for the platform "{platform}": {", ".join(elsewhere)}.'
        unshared = [job for job, fields in jobs.items() if "all" not in CiJobsTest.PLATFORM.findall(fields["if"])]
        assert not unshared, f"These jobs of the engine leave out a run of every platform: {', '.join(unshared)}."

    def test_the_dynamic_runtime_of_the_web_builds_only_in_the_workflow_of_the_browsers(self):
        # Only a web editor runs the dynamic runtime, which compiles the engine a second time, so the engine of a push builds the web SDK that apps link alone.
        building = [path.name for path in CiJobsTest.workflows() for line in path.read_text(encoding="utf-8").splitlines() if "sdk build" in line and CiJobsTest.DYNAMIC_RUNTIME in line]
        assert building == [CiJobsTest.BROWSERS], f"These workflows build the dynamic runtime of the web instead of the one of the browsers alone: {', '.join(building)}."

    def test_the_apps_and_the_devices_run_only_in_the_workflows_of_their_families(self):
        engine = [job for job, text in CiJobsTest.read_job_texts(CiJobsTest.WORKFLOW).items() if any(word in text for word in CiJobsTest.APP_WORDS)]
        assert not engine, f"These jobs of the engine test apps, samples or devices: {', '.join(engine)}."

        # A family runs every job of its workflow, so it takes no input, and holds its jobs itself, since GitHub lists a workflow that only other workflows call among those that nobody can start.
        families = CiJobsTest.families()
        assert families, "CI has no workflow of a family of devices."
        wrong = [path.name for path in families if CiJobsTest.triggers(path) != ["workflow_dispatch"] or "    inputs:" in path.read_text(encoding="utf-8")]
        assert not wrong, f"These workflows of the families of devices start otherwise than by hand alone or take inputs: {', '.join(wrong)}."
        called = [path.name for path in CiJobsTest.workflows() if "workflow_call" in CiJobsTest.triggers(path) or "uses: ./.github/workflows/" in path.read_text(encoding="utf-8")]
        assert not called, f"These workflows call another workflow or are called by one: {', '.join(called)}."

    def test_the_carplay_ui_tests_run_only_on_their_runner_while_the_variable_names_the_mac_of_the_project(self):
        workflows = {path.name: CiJobsTest.read_jobs(path) for path in CiJobsTest.workflows()}
        carplay = {name: jobs for name, jobs in workflows.items() if any(fields["runs-on"] == CiJobsTest.CARPLAY_RUNNER for fields in jobs.values())}

        assert list(carplay) == ["carplay.yml"], (
            f"The jobs that run on the runner with the label {CiJobsTest.CARPLAY_RUNNER} belong to {', '.join(carplay) or 'no workflow'} instead of carplay.yml alone."
        )
        # Every job of the workflow of CarPlay serves only its UI tests, so none of them runs while the variable names no Mac of the project.
        unguarded = [job for job, fields in carplay["carplay.yml"].items() if fields.get("if") != CiJobsTest.MAC_VARIABLE]
        assert not unguarded, f"These jobs of CarPlay run without the condition that the variable HAYLEN_MAC_RUNNER names the Mac of the project: {', '.join(unguarded)}."
        guarded = [f"{name}, {job}" for name, jobs in workflows.items() if name != "carplay.yml" for job, fields in jobs.items() if CiJobsTest.MAC_VARIABLE in fields.get("if", "")]
        assert not guarded, f"These jobs outside the workflow of CarPlay wait for the Mac of the project: {', '.join(guarded)}."
