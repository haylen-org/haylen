import importlib.util
import re
import subprocess
import textwrap
from dataclasses import dataclass
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.repository import Repository


class CiJobsTest:
    """Every job of CI starts only when the plan of the run lists it, from the one table of paths that the plan holds, and ends within a bound of its own, so a step that hangs fails its job in minutes instead of holding a runner until the limit of six hours of GitHub, a run of the scope of one system takes no runner of another system besides the SDKs that its jobs take, and every step does one thing, since GitHub refuses to start a workflow with a step that runs nothing or runs two things."""

    WORKFLOW = Repository.ROOT / ".github" / "workflows" / "ci.yml"
    PLAN = Repository.ROOT / ".github" / "actions" / "plan" / "plan.py"
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    FIELD = re.compile(r"^    (?P<field>if|needs|runs-on|timeout-minutes): (?P<value>.+)$")
    # The jobs that start without the plan: the plan itself and the format, which every run starts.
    UNPLANNED = ("plan", "format")
    CONDITION = "contains(fromJSON(needs.plan.outputs.jobs), '{job}')"
    # The jobs that only the one runner of the Mac of the project that holds the permissions of the CarPlay UI tests runs, which run only while the repository variable names the Mac of the project.
    MAC_CONDITION = " && vars.HAYLEN_MAC_RUNNER != ''"
    CARPLAY_RUNNER = "haylen-carplay"
    # The Macs of the project run the macOS jobs of the full matrix alone, so the lines take only hosted runners.
    MAC_RUNNER = "${{ inputs.scope == 'full' && vars.HAYLEN_MAC_RUNNER || 'xcode-27' }}"
    RUNNERS: ClassVar[dict[str, str]] = {"ubuntu-latest": "linux", "windows-latest": "windows", "xcode-27": "macos", MAC_RUNNER: "macos", CARPLAY_RUNNER: "macos"}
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
            field = CiJobsTest.FIELD.match(line)
            if field and job:
                jobs[job][field["field"]] = field["value"]
        return jobs

    @staticmethod
    def plan() -> type:
        specification = importlib.util.spec_from_file_location("plan", CiJobsTest.PLAN)
        assert specification is not None
        assert specification.loader is not None
        module = importlib.util.module_from_spec(specification)
        specification.loader.exec_module(module)
        return module.CiPlan

    @staticmethod
    def needs(fields: dict[str, str]) -> tuple[str, ...]:
        return tuple(need for need in fields.get("needs", "").strip("[]").split(", ") if need and need != "plan")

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

    def test_every_job_starts_from_its_entry_in_the_table_of_the_plan(self):
        jobs = CiJobsTest.read_jobs()
        plan = CiJobsTest.plan()

        planned = [job for job in jobs if job not in CiJobsTest.UNPLANNED]
        unlisted = [job for job in planned if job not in plan.JOBS]
        assert not unlisted, f"These jobs of CI have no entry in the table of paths of the plan: {', '.join(unlisted)}."
        missing = [job for job in plan.JOBS if job not in jobs]
        assert not missing, f"The table of the plan names jobs that CI does not have: {', '.join(missing)}."
        unconditioned = [job for job in planned if jobs[job].get("if") != CiJobsTest.CONDITION.format(job=job) + (CiJobsTest.MAC_CONDITION if plan.JOBS[job].project_mac else "")]
        assert not unconditioned, f"These jobs of CI start without the condition that the plan lists them: {', '.join(unconditioned)}."
        unwaited = [job for job in planned if "plan" not in jobs[job].get("needs", "")]
        assert not unwaited, f"These jobs of CI do not wait for the plan: {', '.join(unwaited)}."
        other_needs = [job for job in planned if CiJobsTest.needs(jobs[job]) != plan.JOBS[job].needs]
        assert not other_needs, f"These jobs of CI take other jobs than the table of the plan says: {', '.join(other_needs)}."
        other_runners = [job for job in planned if CiJobsTest.RUNNERS.get(jobs[job]["runs-on"]) != plan.JOBS[job].runner]
        assert not other_runners, f"These jobs of CI run on another runner than the table of the plan says: {', '.join(other_runners)}."
        assert all(field not in jobs["format"] for field in ("if", "needs")), "The format of CI waits for something, though every run starts it at once."

    def test_every_rule_of_the_table_of_paths_takes_a_file_of_the_repository(self):
        plan = CiJobsTest.plan()
        files = subprocess.run(["git", "ls-files"], cwd=Repository.ROOT, capture_output=True, text=True, check=True).stdout.splitlines()

        taken = {next(index for index, (pattern, _) in enumerate(plan.PATTERNS) if pattern.match(path)) for path in files}
        idle = [pattern for index, (pattern, _) in enumerate(plan.RULES) if index not in taken]
        assert not idle, f"These rules of the table of paths of the plan take no file of the repository, since none exists or a rule before them takes it: {', '.join(idle)}."
        unknown = [pattern for pattern, areas in plan.RULES if not areas <= frozenset(plan.AREAS)]
        assert not unknown, f"These rules of the table of paths of the plan name areas that no job knows: {', '.join(unknown)}."

    @pytest.mark.parametrize(
        ("scope", "files", "expected"),
        [
            ("push", ["README.md", "docs/core/plugins.md", "extras/images/logo.png"], ["format"]),
            ("push", ["tools/haylen/cli/application.py", "tools/tests/repository/test_docs.py"], ["format"]),
            ("push", ["samples/tests/source/main.lua"], ["format"]),
            ("push", ["engine/src/ui/Gui.cpp"], ["format", "linux-tests", "macos-tests"]),
            ("push", ["engine/src/platform/apple/AppleSystem.mm"], ["format", "macos-tests"]),
            ("push", ["engine/src/gpu/d3d12/Device.cpp"], ["format", "windows-tests"]),
            ("push", ["engine/src/gpu/direct3d/CompileQueue.cpp"], ["format", "linux-tests", "windows-tests", "macos-tests"]),
            ("push", ["engine/src/gpu/vulkan/Device.cpp"], ["format", "linux-tests", "windows-tests"]),
            ("push", ["engine/src/gpu/webgpu/Device.cpp"], ["format"]),
            ("push", [".github/workflows/ci.yml"], ["format", "linux-tests", "windows-tests", "macos-tests"]),
            ("changed", ["tools/tests/repository/test_docs.py"], ["format"]),
            ("changed", ["tools/tests/extensions/test_external_port.py"], ["format", "port"]),
            ("changed", ["engine/src/gpu/webgpu/Device.cpp"], ["format", "linux-sdk", "web-sdk", "web-gpu", "web-apps"]),
            ("changed", ["engine/platform/android/haylen/build.gradle.kts"], ["format", "linux-sdk", "android-sdk", "android-gpu", "android-apps", "android-ui"]),
            ("changed", ["engine/src/gpu/d3d11/Device.cpp"], ["format", "windows-sdk", "windows-tests", "windows-apps"]),
            ("changed", ["engine/src/ui/Gui.cpp"], ["format", "linux-tests", "sanitizers", "gcc", "test-project", "fuzz", "port", "macos-tests"]),
            ("push", ["tools/haylen/platforms/apple/apple_backend.py"], ["format"]),
            ("changed", ["tools/haylen/platforms/desktop/desktop_backend.py"], ["format", "linux-sdk", "linux-apps", "windows-sdk", "windows-apps", "macos-sdk", "macos-gpu"]),
            (
                "changed",
                ["tools/haylen/pipeline/app_build.py"],
                [
                    "format",
                    "linux-sdk",
                    "port",
                    "linux-apps",
                    "android-sdk",
                    "android-apps",
                    "web-sdk",
                    "web-apps",
                    "windows-sdk",
                    "windows-apps",
                    "apple-simulator-sdk",
                    "apple-sdk",
                    "macos-sdk",
                    "apple-apps",
                ],
            ),
        ],
    )
    def test_a_range_starts_the_jobs_of_the_areas_it_touches(self, scope: str, files: list[str], expected: list[str]):
        plan = CiJobsTest.plan()

        jobs = plan.select(scope, files)

        assert sorted(jobs) == sorted(expected)

    @pytest.mark.parametrize(("scope", "runner"), [("linux", "linux"), ("windows", "windows"), ("apple", "macos")])
    def test_the_scope_of_one_system_runs_exactly_its_jobs(self, scope: str, runner: str):
        plan = CiJobsTest.plan()

        jobs = plan.select(scope, [])

        own = [name for name, job in plan.JOBS.items() if job.runner == runner and not job.project_mac]
        left_out = [job for job in own if job not in jobs]
        assert not left_out, f'The scope "{scope}" leaves out these jobs of its system: {", ".join(left_out)}.'
        taken = {need for job in own for need in plan.JOBS[job].needs}
        foreign = [job for job in jobs if job not in own and job not in taken and not plan.JOBS[job].always]
        assert not foreign, f'The scope "{scope}" runs these jobs of other systems, which no job of its system takes: {", ".join(foreign)}.'
        project_mac = [job for job in jobs if plan.JOBS[job].project_mac]
        assert not project_mac, f'The scope "{scope}" waits for the Mac of the project in these jobs: {", ".join(project_mac)}.'

    def test_only_the_full_scope_runs_every_job_and_the_jobs_of_the_mac_of_the_project(self):
        plan = CiJobsTest.plan()

        assert plan.select("full", []) == list(plan.JOBS)
        project_mac = [name for name, job in plan.JOBS.items() if job.project_mac]
        assert project_mac, "The table of the plan names no job that only the Mac of the project runs."
        for scope in plan.SCOPES:
            if scope != "full":
                assert not set(project_mac) & set(plan.select(scope, [".github/workflows/ci.yml"])), f'The scope "{scope}" runs a job that only the Mac of the project runs.'

    def test_a_scope_that_the_workflow_does_not_have_is_an_error(self):
        plan = CiJobsTest.plan()

        with pytest.raises(plan.PlanError, match=re.escape('The scope "nightly" is not a scope of the workflow.')):
            plan.select("nightly", [])

    def test_the_scopes_of_the_workflow_are_the_scopes_of_the_plan(self):
        plan = CiJobsTest.plan()
        workflow = CiJobsTest.WORKFLOW.read_text(encoding="utf-8")

        assert f"options: [{', '.join(scope for scope in plan.SCOPES if scope != 'push')}]" in workflow, (
            "The scopes that a run started by hand offers differ from the scopes of the plan besides the scope of a push."
        )

    def test_only_the_full_scope_runs_on_the_macs_of_the_project(self):
        jobs = CiJobsTest.read_jobs()

        on_the_mac = [job for job, fields in jobs.items() if "HAYLEN_MAC_RUNNER" in fields["runs-on"] and fields["runs-on"] != CiJobsTest.MAC_RUNNER]
        assert not on_the_mac, f"These jobs of CI run on a Mac of the project outside the full scope: {', '.join(on_the_mac)}."

    def test_the_carplay_ui_tests_run_only_on_their_runner_while_the_variable_names_the_mac_of_the_project(self):
        jobs = CiJobsTest.read_jobs()

        carplay = [job for job, fields in jobs.items() if fields["runs-on"] == CiJobsTest.CARPLAY_RUNNER]
        assert carplay, f"The workflow of CI holds no job that runs on the runner with the label {CiJobsTest.CARPLAY_RUNNER}."
        unguarded = [job for job in carplay if not jobs[job].get("if", "").endswith(CiJobsTest.MAC_CONDITION)]
        assert not unguarded, (
            f"These jobs of CI run on the runner with the label {CiJobsTest.CARPLAY_RUNNER} without the condition that the variable HAYLEN_MAC_RUNNER names the Mac of the project: {', '.join(unguarded)}."
        )
        guarded = [job for job, fields in jobs.items() if fields.get("if", "").endswith(CiJobsTest.MAC_CONDITION) and fields["runs-on"] != CiJobsTest.CARPLAY_RUNNER]
        assert not guarded, f"These jobs of CI wait for the Mac of the project but run elsewhere than on the runner with the label {CiJobsTest.CARPLAY_RUNNER}: {', '.join(guarded)}."

    def test_the_full_matrix_plays_the_test_project_on_metal(self):
        texts = CiJobsTest.read_job_texts()
        plan = CiJobsTest.plan()

        players = [job for job, text in texts.items() if CiJobsTest.METAL_RUN in text]
        assert players, "No job of CI plays the test project on Metal, so a defect that only a real GPU device shows passes the full matrix."
        unplanned = [job for job in players if job not in plan.select("full", [])]
        assert not unplanned, f"The full matrix leaves out these jobs of CI that play the test project on Metal: {', '.join(unplanned)}."
