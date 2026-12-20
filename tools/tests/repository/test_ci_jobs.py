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
    """Every job of CI starts only when the plan of the run lists it, from the one table of paths that the plan holds, and ends within a bound of its own, so a step that hangs fails its job in minutes instead of holding a runner until the limit of six hours of GitHub, a run of the scope of one platform runs the engine of that platform alone, the device tests start only by hand from the workflow "Device tests", and every step does one thing, since GitHub refuses to start a workflow with a step that runs nothing or runs two things."""

    WORKFLOW = Repository.ROOT / ".github" / "workflows" / "ci.yml"
    DEVICE_WORKFLOW = Repository.ROOT / ".github" / "workflows" / "device-tests.yml"
    PLAN = Repository.ROOT / ".github" / "actions" / "plan" / "plan.py"
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    FIELD = re.compile(r"^    (?P<field>if|needs|runs-on|timeout-minutes): (?P<value>.+)$")
    # The jobs that start without the plan: the plan itself and the format, which every run starts.
    UNPLANNED = ("plan", "format")
    CONDITION = "contains(fromJSON(needs.plan.outputs.jobs), '{job}')"
    # The jobs that only the one runner of the Mac of the project that holds the permissions of the CarPlay UI tests runs, which run only while the repository variable names the Mac of the project.
    MAC_CONDITION = " && vars.HAYLEN_MAC_RUNNER != ''"
    CARPLAY_RUNNER = "haylen-carplay"
    # The Macs of the project run the macOS jobs of the runs started by hand alone, so pull requests and pushes to "main" take only hosted runners.
    MAC_RUNNER = "${{ github.event_name == 'workflow_dispatch' && vars.HAYLEN_MAC_RUNNER || 'xcode-27' }}"
    RUNNERS: ClassVar[dict[str, str]] = {"ubuntu-latest": "linux", "windows-latest": "windows", "xcode-27": "macos", MAC_RUNNER: "macos", CARPLAY_RUNNER: "macos"}
    # The system of the runners of the jobs of each platform, whose Android and web SDKs build on Linux.
    PLATFORM_RUNNERS: ClassVar[dict[str, str]] = {"linux": "linux", "android": "linux", "web": "linux", "windows": "windows", "apple": "macos"}
    # The format and the tests of the tooling start in every run of the engine without the plan, and in no run of the device tests.
    FORMAT_CONDITION = "${{ !inputs.suite }}"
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
        files = [*sorted(CiJobsTest.GITHUB.glob("workflows/*.yml")), *sorted(CiJobsTest.GITHUB.glob("actions/*/action.yml"))]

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
        unconditioned = [
            job for job in planned if jobs[job].get("if") != CiJobsTest.CONDITION.format(job=job) + (CiJobsTest.MAC_CONDITION if jobs[job]["runs-on"] == CiJobsTest.CARPLAY_RUNNER else "")
        ]
        assert not unconditioned, f"These jobs of CI start without the condition that the plan lists them: {', '.join(unconditioned)}."
        unwaited = [job for job in planned if "plan" not in jobs[job].get("needs", "")]
        assert not unwaited, f"These jobs of CI do not wait for the plan: {', '.join(unwaited)}."
        other_needs = [job for job in planned if CiJobsTest.needs(jobs[job]) != plan.JOBS[job].needs]
        assert not other_needs, f"These jobs of CI take other jobs than the table of the plan says: {', '.join(other_needs)}."
        engine = [job for job in planned if plan.JOBS[job].platform != plan.DEVICES]
        other_runners = [job for job in engine if CiJobsTest.RUNNERS.get(jobs[job]["runs-on"]) != CiJobsTest.PLATFORM_RUNNERS[plan.JOBS[job].platform]]
        assert not other_runners, f"These jobs of CI run on another system than the platform that the table of the plan gives them: {', '.join(other_runners)}."
        assert "needs" not in jobs["format"], "The format of CI waits for something, though every run of the engine starts it at once."
        assert jobs["format"].get("if") == CiJobsTest.FORMAT_CONDITION, "The format of CI starts in the runs of the device tests, or not in every run of the engine."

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
            ("pull-request", ["README.md", "docs/core/plugins.md", "extras/images/logo.png"], ["format"]),
            ("pull-request", ["tools/haylen/cli/application.py", "tools/tests/repository/test_docs.py"], ["format"]),
            ("pull-request", ["samples/tests/source/main.lua"], ["format"]),
            ("pull-request", ["engine/src/ui/Gui.cpp"], ["format", "linux-tests", "macos-tests"]),
            ("pull-request", ["engine/src/platform/apple/AppleSystem.mm"], ["format", "macos-tests"]),
            ("pull-request", ["engine/src/gpu/d3d12/Device.cpp"], ["format", "windows-tests"]),
            ("pull-request", ["engine/src/gpu/direct3d/CompileQueue.cpp"], ["format", "linux-tests", "windows-tests", "macos-tests"]),
            ("pull-request", ["engine/src/gpu/vulkan/Device.cpp"], ["format", "linux-tests", "windows-tests"]),
            ("pull-request", ["engine/src/gpu/webgpu/Device.cpp"], ["format"]),
            ("pull-request", ["tools/haylen/platforms/apple/apple_backend.py"], ["format"]),
            ("pull-request", [".github/workflows/ci.yml"], ["format", "linux-tests", "windows-tests", "macos-tests"]),
            ("push", ["README.md", "docs/core/plugins.md"], ["format"]),
            ("push", ["tools/tests/repository/test_docs.py"], ["format"]),
            ("push", ["tools/tests/extensions/test_external_port.py"], ["format", "port"]),
            ("push", ["engine/src/gpu/webgpu/Device.cpp"], ["format", "linux-sdk", "web-sdk", "web-gpu", "web-apps"]),
            ("push", ["engine/platform/android/haylen/build.gradle.kts"], ["format", "linux-sdk", "android-sdk", "android-gpu", "android-apps"]),
            ("push", ["engine/src/gpu/d3d11/Device.cpp"], ["format", "windows-sdk", "windows-tests", "windows-apps"]),
            ("push", ["engine/src/ui/Gui.cpp"], ["format", "linux-tests", "sanitizers", "gcc", "test-project", "fuzz", "port", "macos-tests"]),
            ("push", ["tools/haylen/platforms/apple/apple_backend.py"], ["format", "web-sdk", "apple-simulator-sdk", "apple-sdk", "macos-sdk", "apple-apps"]),
            ("push", ["tools/haylen/platforms/desktop/desktop_backend.py"], ["format", "linux-sdk", "linux-apps", "windows-sdk", "windows-apps", "macos-sdk", "macos-gpu"]),
            ("full", ["engine/src/gpu/webgpu/Device.cpp"], ["format", "linux-sdk", "web-sdk", "web-gpu", "web-apps"]),
            (
                "full",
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

    @pytest.mark.parametrize("scope", ["linux", "apple", "windows", "android", "web"])
    def test_the_scope_of_a_platform_runs_exactly_the_engine_of_that_platform(self, scope: str):
        plan = CiJobsTest.plan()

        jobs = plan.select(scope, [".github/workflows/ci.yml"])

        own = [name for name, job in plan.JOBS.items() if job.platform == scope]
        left_out = [job for job in own if job not in jobs]
        assert not left_out, f'The scope "{scope}" leaves out these jobs of its platform: {", ".join(left_out)}.'
        taken = {need for job in own for need in plan.JOBS[job].needs}
        foreign = [job for job in jobs if job not in own and job not in taken and not plan.JOBS[job].always]
        assert not foreign, f'The scope "{scope}" runs these jobs of other platforms, which no job of its platform takes: {", ".join(foreign)}.'

    @pytest.mark.parametrize("scope", ["linux", "windows", "android", "web"])
    def test_the_scope_of_a_platform_takes_no_mac(self, scope: str):
        plan = CiJobsTest.plan()
        jobs = CiJobsTest.read_jobs()

        on_a_mac = [job for job in plan.select(scope, None) if CiJobsTest.RUNNERS.get(jobs[job]["runs-on"]) == "macos"]
        assert not on_a_mac, f'The scope "{scope}" takes a Mac in these jobs: {", ".join(on_a_mac)}.'

    def test_the_full_scope_without_a_range_runs_every_job_of_the_engine(self):
        plan = CiJobsTest.plan()

        engine = [name for name, job in plan.JOBS.items() if job.platform != plan.DEVICES]
        assert plan.select("full", None) == engine
        assert plan.select("push", None) == engine

    @pytest.mark.parametrize("scope", ["full", "linux", "apple", "windows", "android", "web", "pull-request", "push"])
    def test_only_the_device_tests_start_a_device_job(self, scope: str):
        plan = CiJobsTest.plan()

        devices = [job for job in plan.select(scope, None) if plan.JOBS[job].platform == plan.DEVICES]
        assert not devices, f'The scope "{scope}" starts these device tests, which only the workflow "Device tests" starts: {", ".join(devices)}.'

    @pytest.mark.parametrize(
        ("suite", "expected"),
        [
            ("apple", ["apple-simulator-sdk", "apple-ui"]),
            ("carplay", ["apple-simulator-sdk", "carplay-ui"]),
            ("mac", ["apple-sdk", "macos-ui"]),
            ("android", ["linux-sdk", "android-sdk", "android-ui"]),
            ("all", ["linux-sdk", "android-sdk", "apple-simulator-sdk", "apple-sdk", "apple-ui", "carplay-ui", "macos-ui", "android-ui"]),
        ],
    )
    def test_a_suite_of_device_tests_starts_its_jobs_with_the_sdks_they_take(self, suite: str, expected: list[str]):
        plan = CiJobsTest.plan()

        jobs = plan.select(plan.DEVICES, None, suite)

        assert sorted(jobs) == sorted(expected)

    def test_every_suite_of_device_tests_starts_a_job(self):
        plan = CiJobsTest.plan()

        idle = [suite for suite in plan.SUITES if suite != "all" and not any(job.suite == suite for job in plan.JOBS.values())]
        assert not idle, f"These suites of the device tests start no job: {', '.join(idle)}."

    def test_a_scope_or_a_suite_that_the_workflows_do_not_have_is_an_error(self):
        plan = CiJobsTest.plan()

        with pytest.raises(plan.PlanError, match=re.escape('The scope "nightly" is not a scope of the workflow.')):
            plan.select("nightly", None)
        with pytest.raises(plan.PlanError, match=re.escape('The suite "tv" does not go with the scope "devices".')):
            plan.select(plan.DEVICES, None, "tv")
        with pytest.raises(plan.PlanError, match=re.escape('The suite "apple" does not go with the scope "full".')):
            plan.select("full", None, "apple")

    def test_the_inputs_of_the_workflows_are_the_scopes_and_suites_of_the_plan(self):
        plan = CiJobsTest.plan()
        workflow = CiJobsTest.WORKFLOW.read_text(encoding="utf-8")
        devices = CiJobsTest.DEVICE_WORKFLOW.read_text(encoding="utf-8")

        assert f"options: [{', '.join(plan.SCOPES)}]" in workflow, "The scopes that a run started by hand offers differ from the scopes of the plan."
        assert f"options: [{', '.join(plan.SUITES)}]" in devices, 'The suites that the workflow "Device tests" offers differ from the suites of the plan.'

    def test_the_device_tests_start_only_by_hand_and_call_the_workflow_of_ci(self):
        devices = CiJobsTest.DEVICE_WORKFLOW.read_text(encoding="utf-8")
        triggers = devices.split("\non:\n", 1)[1].split("\n\n", 1)[0]

        started = [line.strip() for line in triggers.splitlines() if re.match(r"^  [a-z_]+:$", line)]
        assert started == ["workflow_dispatch:"], f'The workflow "Device tests" starts on more than a run by hand: {", ".join(started)}.'
        assert "    uses: ./.github/workflows/ci.yml" in devices, 'The workflow "Device tests" does not call the workflow of CI.'
        assert "      suite: ${{ inputs.suite }}" in devices, 'The workflow "Device tests" does not hand its suite to the workflow of CI.'

    def test_only_the_runs_started_by_hand_run_on_the_macs_of_the_project(self):
        jobs = CiJobsTest.read_jobs()

        on_the_mac = [job for job, fields in jobs.items() if "HAYLEN_MAC_RUNNER" in fields["runs-on"] and fields["runs-on"] != CiJobsTest.MAC_RUNNER]
        assert not on_the_mac, f"These jobs of CI run on a Mac of the project outside the runs started by hand: {', '.join(on_the_mac)}."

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

    def test_the_apple_scope_plays_the_test_project_on_metal(self):
        texts = CiJobsTest.read_job_texts()
        plan = CiJobsTest.plan()

        players = [job for job, text in texts.items() if CiJobsTest.METAL_RUN in text]
        assert players, "No job of CI plays the test project on Metal, so a defect that only a real GPU device shows passes every run."
        unplanned = [job for job in players if job not in plan.select("apple", None)]
        assert not unplanned, f'The scope "apple" leaves out these jobs of CI that play the test project on Metal: {", ".join(unplanned)}.'
