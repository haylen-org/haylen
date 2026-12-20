import json
import os
import re
import subprocess
import sys
from dataclasses import dataclass
from glob import translate
from pathlib import Path
from typing import ClassVar


class CiPlan:
    """Chooses the jobs of a run of continuous integration from its scope, and for a pull request, a push to the default branch and the scope "full" from the files that its range of commits changes, through one table of paths.

    The command "<scope> <suite> [<range>]" writes the list of the jobs of the run into the output "jobs" of the step and prints a report of the choice in Markdown. Each rule of the table names the areas that the files of a pattern touch, and each job names the platform it proves and the areas whose files it tests, so a run starts a job when its range touches one of them, with the jobs whose SDKs that job takes. The suite names the device tests of a run of the workflow "Device tests", which no other run starts, and is empty in every other run.
    """

    @dataclass(frozen=True)
    class Job:
        """A job of the workflow: the platform that it proves, or "devices" for a suite of device tests, the areas whose files select it, the jobs whose SDKs it takes, whether a pull request runs it, whether every run of the engine starts it and the suite of device tests that it belongs to."""

        platform: str
        areas: frozenset[str]
        needs: tuple[str, ...] = ()
        pull_request: bool = False
        always: bool = False
        suite: str = ""

    class PlanError(Exception):
        """A range of commits that git cannot compare, or a scope or a suite that the workflows do not have."""

    # The scopes of the runs started by hand, the scopes of a pull request and of a push to the default branch, and the scope of the device tests with their suites.
    SCOPES = ("full", "linux", "apple", "windows", "android", "web")
    EVENTS = ("pull-request", "push")
    DEVICES = "devices"
    PLATFORMS = ("linux", "apple", "windows", "android", "web")
    SUITES = ("all", "apple", "carplay", "mac", "android")
    AREAS = ("engine", "tooling", "samples", "port", "linux", "windows", "macos", "ios", "android", "web", "desktop-tooling", "apple-tooling", "android-tooling", "web-tooling")
    NONE: frozenset[str] = frozenset()
    EVERY = frozenset(AREAS)
    APPLE = frozenset({"macos", "ios"})
    ENGINE = frozenset({"engine"})
    SDL = frozenset({"engine", "linux", "macos", "windows", "ios", "web"})
    POSIX = frozenset({"engine", "linux", "macos", "ios", "android"})
    VULKAN = frozenset({"linux", "windows", "android"})
    OPENGL = frozenset({"linux", "windows", "android", "web"})

    # The rules in order, where the first pattern that matches a changed file names the areas that the file touches. A file that no narrower rule names touches every area, the workflow and its actions among them.
    RULES: tuple[tuple[str, frozenset[str]], ...] = (
        # Text, pictures and settings that no build reads, which the format job checks.
        ("**/*.md", NONE),
        ("extras/**", NONE),
        ("LICENSE", NONE),
        (".clang-format", NONE),
        (".clang-tidy", NONE),
        (".editorconfig", NONE),
        (".gitignore", NONE),
        (".github/FUNDING.yml", NONE),
        # The tests of the tooling and the art tools, which the format job runs, besides the proof of an external port, which the job "port" runs.
        ("tools/tests/extensions/**", frozenset({"port"})),
        ("tools/tests/data/**", frozenset({"port"})),
        ("tools/tests/**", NONE),
        ("tools/haylen_art/**", NONE),
        # The code of Apple platforms, which builds only for them.
        ("engine/src/platform/apple/**", APPLE),
        ("engine/src/platform/sdl/apple/**", APPLE),
        ("engine/include/haylen/platform/apple/**", APPLE),
        ("engine/platform/apple/**", APPLE),
        ("engine/src/gpu/metal/**", APPLE),
        ("engine/tests/gpu/metal/**", APPLE),
        ("engine/tests/gpu/apple/**", APPLE),
        ("engine/tests/gpu/support/apple/**", APPLE),
        ("engine/tests/ui/apple/**", APPLE),
        ("engine/cmake/haylen-apple-config.cmake", APPLE),
        ("engine/cmake/haylen-catalyst.toolchain.cmake", APPLE),
        ("engine/cmake/haylen-framework.cmake", APPLE),
        # The code of Windows. The platform folder holds parts that every build compiles, and the queue of the compilations of Direct3D runs in the engine tests of every desktop.
        ("engine/src/platform/windows/**", frozenset({"windows", "engine"})),
        ("engine/src/gpu/direct3d/**", frozenset({"windows", "engine"})),
        ("engine/src/gpu/d3d11/**", frozenset({"windows"})),
        ("engine/src/gpu/d3d12/**", frozenset({"windows"})),
        ("engine/src/*/windows/**", frozenset({"windows"})),
        ("engine/platform/windows/**", frozenset({"windows"})),
        ("engine/tests/gpu/d3d12/**", frozenset({"windows"})),
        ("engine/tests/gpu/direct3d/**", frozenset({"windows"})),
        ("engine/tests/ui/windows/**", frozenset({"windows"})),
        ("engine/tests/support/windows/**", frozenset({"windows"})),
        ("haylen.cmd", frozenset({"windows"})),
        # The code of Android, whose platform folder holds parts that every build compiles.
        ("engine/src/platform/android/**", frozenset({"android", "engine"})),
        ("engine/platform/android/**", frozenset({"android"})),
        ("engine/tests/gpu/android/**", frozenset({"android"})),
        ("engine/tests/gpu/support/android/**", frozenset({"android"})),
        ("engine/tests/ui/android/**", frozenset({"android"})),
        # The code of the web, whose worker layer every build compiles for its tests.
        ("engine/src/platform/web/**", frozenset({"web"})),
        ("engine/src/platform/worker/**", frozenset({"web", "engine"})),
        ("engine/tests/platform/worker/**", frozenset({"web", "engine"})),
        ("engine/platform/web/**", frozenset({"web"})),
        ("engine/src/gpu/webgpu/**", frozenset({"web"})),
        ("engine/tests/gpu/web/**", frozenset({"web"})),
        ("engine/tests/gpu/webgpu/**", frozenset({"web"})),
        ("engine/tests/web/**", frozenset({"web"})),
        ("engine/tests/support/web/**", frozenset({"web"})),
        # The code of Linux, whose platform folder holds parts that every build compiles.
        ("engine/src/platform/linux/**", frozenset({"linux", "engine"})),
        # The code that several platforms share.
        ("engine/src/platform/sdl/**", SDL),
        ("engine/tests/platform/sdl/**", SDL),
        ("engine/src/*/posix/**", POSIX),
        ("engine/src/gpu/vulkan/**", VULKAN),
        ("engine/tests/gpu/vulkan/**", VULKAN),
        ("engine/src/gpu/renderdoc/**", VULKAN),
        ("engine/src/gpu/opengl/**", OPENGL),
        ("engine/tests/gpu/opengl/**", OPENGL),
        # The backend and the engine port of each platform, which its SDK and apps jobs run.
        ("tools/haylen/platforms/desktop/**", frozenset({"desktop-tooling"})),
        ("tools/haylen/platforms/player/**", frozenset({"desktop-tooling"})),
        ("tools/haylen/platforms/apple/**", frozenset({"apple-tooling"})),
        ("tools/haylen/platforms/android/**", frozenset({"android-tooling"})),
        ("tools/haylen/platforms/web/**", frozenset({"web-tooling"})),
        # The engine, which the engine tests and the checks of Linux prove, the tooling, which every job that builds apps runs, and the samples.
        ("engine/**", ENGINE),
        ("CMakeLists.txt", ENGINE),
        ("templates/**", frozenset({"engine", "tooling"})),
        ("tools/haylen/**", frozenset({"tooling"})),
        ("samples/**", frozenset({"samples"})),
        ("**", EVERY),
    )
    PATTERNS = tuple((re.compile(translate(pattern, recursive=True, include_hidden=True)), areas) for pattern, areas in RULES)

    # Every job of the workflow besides this plan, by the platform it proves, with the SDK jobs of each platform first, so they take the runners first, and the device tests last.
    JOBS: ClassVar[dict[str, Job]] = {
        "format": Job("linux", EVERY, always=True),
        "linux-sdk": Job("linux", frozenset({"linux", "desktop-tooling"})),
        "linux-tests": Job("linux", frozenset({"engine", "linux"}), pull_request=True),
        "sanitizers": Job("linux", frozenset({"engine", "linux"})),
        "gcc": Job("linux", frozenset({"engine", "linux"})),
        "test-project": Job("linux", frozenset({"engine", "linux", "samples"})),
        "fuzz": Job("linux", ENGINE),
        "port": Job("linux", frozenset({"engine", "tooling", "port"})),
        "linux-apps": Job("linux", frozenset({"linux", "tooling", "desktop-tooling"}), ("linux-sdk",)),
        "android-sdk": Job("android", frozenset({"android", "android-tooling"})),
        "android-gpu": Job("android", frozenset({"android", "android-tooling"})),
        "android-apps": Job("android", frozenset({"android", "tooling", "android-tooling"}), ("linux-sdk", "android-sdk")),
        "web-sdk": Job("web", frozenset({"web", "web-tooling"})),
        "web-gpu": Job("web", frozenset({"web", "web-tooling"})),
        "web-apps": Job("web", frozenset({"web", "tooling", "samples", "web-tooling"}), ("linux-sdk", "web-sdk")),
        "windows-sdk": Job("windows", frozenset({"windows", "desktop-tooling"})),
        "windows-tests": Job("windows", frozenset({"windows"}), pull_request=True),
        "windows-apps": Job("windows", frozenset({"windows", "tooling", "desktop-tooling"}), ("windows-sdk",)),
        "apple-simulator-sdk": Job("apple", frozenset({"ios", "apple-tooling"})),
        "apple-sdk": Job("apple", frozenset({"macos", "ios", "apple-tooling"})),
        "macos-sdk": Job("apple", frozenset({"macos", "desktop-tooling"})),
        "macos-tests": Job("apple", frozenset({"engine", "macos"}), pull_request=True),
        "macos-gpu": Job("apple", frozenset({"macos", "samples", "desktop-tooling"}), ("macos-sdk",)),
        "apple-apps": Job("apple", frozenset({"macos", "ios", "tooling", "samples", "apple-tooling"}), ("apple-simulator-sdk", "apple-sdk", "macos-sdk", "web-sdk")),
        "apple-ui": Job(DEVICES, NONE, ("apple-simulator-sdk",), suite="apple"),
        "carplay-ui": Job(DEVICES, NONE, ("apple-simulator-sdk",), suite="carplay"),
        "macos-ui": Job(DEVICES, NONE, ("apple-sdk",), suite="mac"),
        "android-ui": Job(DEVICES, NONE, ("linux-sdk", "android-sdk"), suite="android"),
    }

    @staticmethod
    def main() -> None:
        scope, suite, *rest = sys.argv[1:]
        try:
            files = CiPlan.changed_files(rest[0]) if rest else None
            jobs = CiPlan.select(scope, files, suite)
        except CiPlan.PlanError as error:
            print(f"::error::{error}")
            raise
        with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as output:
            output.write(f"jobs={json.dumps(jobs)}\n")
        print(CiPlan.report(scope, suite, rest[0] if rest else None, files or [], jobs))

    @staticmethod
    def areas(path: str) -> frozenset[str]:
        """The areas that a changed file touches, from the first rule whose pattern matches its path."""
        return next(areas for pattern, areas in CiPlan.PATTERNS if pattern.match(path))

    @staticmethod
    def touched(files: list[str]) -> frozenset[str]:
        return frozenset(area for path in files for area in CiPlan.areas(path))

    @staticmethod
    def select(scope: str, files: list[str] | None, suite: str = "") -> list[str]:
        """The jobs that a run of the scope starts, in the order of the table, with the jobs whose SDKs they take. A run without a range of commits, such as a run started by hand on the default branch, compares nothing and starts every job of its scope."""
        if scope not in (*CiPlan.SCOPES, *CiPlan.EVENTS, CiPlan.DEVICES):
            raise CiPlan.PlanError(f'The scope "{scope}" is not a scope of the workflow. Name one of {", ".join(f'"{name}"' for name in CiPlan.SCOPES)}.')
        if (scope == CiPlan.DEVICES) != bool(suite) or (suite and suite not in CiPlan.SUITES):
            raise CiPlan.PlanError(
                f'The suite "{suite}" does not go with the scope "{scope}". A run of the device tests names one of {", ".join(f'"{name}"' for name in CiPlan.SUITES)}, and no other run names a suite.'
            )
        touched = None if files is None else CiPlan.touched(files)
        chosen = {name for name, job in CiPlan.JOBS.items() if CiPlan.starts(scope, suite, job, touched)}
        pending = list(chosen)
        while pending:
            for need in CiPlan.JOBS[pending.pop()].needs:
                if need not in chosen:
                    chosen.add(need)
                    pending.append(need)
        return [name for name in CiPlan.JOBS if name in chosen]

    @staticmethod
    def starts(scope: str, suite: str, job: CiPlan.Job, touched: frozenset[str] | None) -> bool:
        """Whether a run of the scope starts the job for itself. The device tests start only the jobs of their suite, and no other run starts a device test. A pull request starts the format and the engine tests whose areas its range touches, a push to the default branch and the scope "full" every job whose areas the range touches, and the scope of a platform every job of that platform."""
        if scope == CiPlan.DEVICES:
            return job.platform == CiPlan.DEVICES and suite in ("all", job.suite)
        if job.platform == CiPlan.DEVICES:
            return False
        if job.always:
            return True
        if scope in CiPlan.PLATFORMS:
            return job.platform == scope
        if scope == "pull-request" and not job.pull_request:
            return False
        return touched is None or bool(job.areas & touched)

    @staticmethod
    def changed_files(revisions: str) -> list[str]:
        """The files that a range of git changes, both paths of a renamed file among them."""
        result = subprocess.run(["git", "diff", "--name-only", "--no-renames", "-z", revisions, "--"], capture_output=True, text=True)
        if result.returncode != 0:
            raise CiPlan.PlanError(f'Git could not list the files that the range "{revisions}" changes: {result.stderr.strip()}')
        return [path for path in result.stdout.split("\0") if path]

    @staticmethod
    def report(scope: str, suite: str, revisions: str | None, files: list[str], jobs: list[str]) -> str:
        """The choice of the run in Markdown: the files and areas of the range, and every job of the table with its platform and whether the run starts it."""
        lines = ["### Jobs of the run", ""]
        if suite:
            lines.append(f'The device tests of the suite "{suite}" start their jobs whatever the commits change.')
        elif revisions is None:
            lines.append(f'The scope "{scope}" compares no range of commits and starts every job of its scope.')
        else:
            areas = [area for area in CiPlan.AREAS if area in CiPlan.touched(files)]
            named = ", ".join(f'"{area}"' for area in areas) or "none"
            lines.append(f'The scope "{scope}" compares the range "{revisions}", whose {len(files)} changed files touch the areas {named}.')
        lines += ["", "| Job | Platform | Runs |", "| --- | --- | --- |"]
        lines += [f"| `{name}` | {job.platform} | {'yes' if name in jobs else 'no'} |" for name, job in CiPlan.JOBS.items()]
        return "\n".join(lines)


if __name__ == "__main__":
    CiPlan.main()
