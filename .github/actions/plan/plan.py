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
    """Chooses the jobs of a run of continuous integration from its scope, and for the scopes "push" and "changed" from the files that its range of commits changes, through one table of paths.

    The command "<scope> [<range>]" writes the list of the jobs of the run into the output "jobs" of the step and prints a report of the choice in Markdown. Each rule of the table names the areas that the files of a pattern touch, and each job names the areas whose files it tests, so a run starts a job when its range touches one of them, with the jobs whose SDKs that job takes.
    """

    @dataclass(frozen=True)
    class Job:
        """A job of the workflow: the system of its runner, the areas whose files select it, the jobs whose SDKs it takes, whether a push runs it, whether only the Mac of the project runs it and whether every run starts it."""

        runner: str
        areas: frozenset[str]
        needs: tuple[str, ...] = ()
        push: bool = False
        project_mac: bool = False
        always: bool = False

    class PlanError(Exception):
        """A range of commits that git cannot compare or a scope that the workflow does not have."""

    SCOPES = ("push", "full", "linux", "windows", "apple", "changed")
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

    # Every job of the workflow besides this plan, by the platform it serves, with the SDK jobs of each platform first, so they take the runners first.
    JOBS: ClassVar[dict[str, Job]] = {
        "format": Job("linux", EVERY, always=True),
        "linux-sdk": Job("linux", frozenset({"linux", "desktop-tooling"})),
        "linux-tests": Job("linux", frozenset({"engine", "linux"}), push=True),
        "sanitizers": Job("linux", frozenset({"engine", "linux"})),
        "gcc": Job("linux", frozenset({"engine", "linux"})),
        "test-project": Job("linux", frozenset({"engine", "linux", "samples"})),
        "fuzz": Job("linux", ENGINE),
        "port": Job("linux", frozenset({"engine", "tooling", "port"})),
        "linux-apps": Job("linux", frozenset({"linux", "tooling", "desktop-tooling"}), ("linux-sdk",)),
        "android-sdk": Job("linux", frozenset({"android", "android-tooling"})),
        "android-gpu": Job("linux", frozenset({"android", "android-tooling"})),
        "android-apps": Job("linux", frozenset({"android", "tooling", "android-tooling"}), ("linux-sdk", "android-sdk")),
        "android-ui": Job("linux", frozenset({"android", "samples", "android-tooling"}), ("linux-sdk", "android-sdk")),
        "web-sdk": Job("linux", frozenset({"web", "web-tooling"})),
        "web-gpu": Job("linux", frozenset({"web", "web-tooling"})),
        "web-apps": Job("linux", frozenset({"web", "tooling", "samples", "web-tooling"}), ("linux-sdk", "web-sdk")),
        "windows-sdk": Job("windows", frozenset({"windows", "desktop-tooling"})),
        "windows-tests": Job("windows", frozenset({"windows"}), push=True),
        "windows-apps": Job("windows", frozenset({"windows", "tooling", "desktop-tooling"}), ("windows-sdk",)),
        "apple-simulator-sdk": Job("macos", frozenset({"ios", "apple-tooling"})),
        "apple-sdk": Job("macos", frozenset({"macos", "ios", "apple-tooling"})),
        "macos-sdk": Job("macos", frozenset({"macos", "desktop-tooling"})),
        "macos-tests": Job("macos", frozenset({"engine", "macos"}), push=True),
        "macos-gpu": Job("macos", frozenset({"macos", "samples", "desktop-tooling"}), ("macos-sdk",)),
        "macos-ui": Job("macos", frozenset({"macos", "samples", "apple-tooling"}), ("apple-sdk",)),
        "apple-ui": Job("macos", frozenset({"ios", "samples", "apple-tooling"}), ("apple-simulator-sdk",)),
        "carplay-ui": Job("macos", frozenset({"ios", "samples", "apple-tooling"}), ("apple-simulator-sdk",), project_mac=True),
        "apple-apps": Job("macos", frozenset({"macos", "ios", "tooling", "samples", "apple-tooling"}), ("apple-simulator-sdk", "apple-sdk", "macos-sdk", "web-sdk")),
    }

    @staticmethod
    def main() -> None:
        scope, *rest = sys.argv[1:]
        try:
            files = CiPlan.changed_files(rest[0]) if rest else []
            jobs = CiPlan.select(scope, files)
        except CiPlan.PlanError as error:
            print(f"::error::{error}")
            raise
        with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as output:
            output.write(f"jobs={json.dumps(jobs)}\n")
        print(CiPlan.report(scope, rest[0] if rest else None, files, jobs))

    @staticmethod
    def areas(path: str) -> frozenset[str]:
        """The areas that a changed file touches, from the first rule whose pattern matches its path."""
        return next(areas for pattern, areas in CiPlan.PATTERNS if pattern.match(path))

    @staticmethod
    def touched(files: list[str]) -> frozenset[str]:
        return frozenset(area for path in files for area in CiPlan.areas(path))

    @staticmethod
    def select(scope: str, files: list[str]) -> list[str]:
        """The jobs that a run of the scope starts, in the order of the table, with the jobs whose SDKs they take."""
        if scope not in CiPlan.SCOPES:
            raise CiPlan.PlanError(f'The scope "{scope}" is not a scope of the workflow. Name one of {", ".join(f'"{name}"' for name in CiPlan.SCOPES)}.')
        touched = CiPlan.touched(files)
        chosen = {name for name, job in CiPlan.JOBS.items() if job.always or CiPlan.starts(scope, job, touched)}
        pending = list(chosen)
        while pending:
            for need in CiPlan.JOBS[pending.pop()].needs:
                if need not in chosen:
                    chosen.add(need)
                    pending.append(need)
        return [name for name in CiPlan.JOBS if name in chosen]

    @staticmethod
    def starts(scope: str, job: CiPlan.Job, touched: frozenset[str]) -> bool:
        """Whether a run of the scope starts the job for itself. The scope "full" starts every job, "linux" and "windows" the jobs of their runners, "apple" the jobs of macOS runners that hosted runners run, "changed" every such job whose areas the range touches and "push" only the engine tests among them."""
        if scope == "full":
            return True
        if scope in ("linux", "windows"):
            return job.runner == scope
        if job.project_mac:
            return False
        if scope == "apple":
            return job.runner == "macos"
        if scope == "push" and not job.push:
            return False
        return bool(job.areas & touched)

    @staticmethod
    def changed_files(revisions: str) -> list[str]:
        """The files that a range of git changes, both paths of a renamed file among them."""
        result = subprocess.run(["git", "diff", "--name-only", "--no-renames", "-z", revisions, "--"], capture_output=True, text=True)
        if result.returncode != 0:
            raise CiPlan.PlanError(f'Git could not list the files that the range "{revisions}" changes: {result.stderr.strip()}')
        return [path for path in result.stdout.split("\0") if path]

    @staticmethod
    def report(scope: str, revisions: str | None, files: list[str], jobs: list[str]) -> str:
        """The choice of the run in Markdown: the files and areas of the range, and every job of the table with its runner and whether the run starts it."""
        lines = ["### Jobs of the run", ""]
        if revisions is None:
            lines.append(f'The scope "{scope}" starts its jobs whatever the commits change.')
        else:
            areas = [area for area in CiPlan.AREAS if area in CiPlan.touched(files)]
            named = ", ".join(f'"{area}"' for area in areas) or "none"
            lines.append(f'The scope "{scope}" compares the range "{revisions}", whose {len(files)} changed files touch the areas {named}.')
        lines += ["", "| Job | Runner | Runs |", "| --- | --- | --- |"]
        lines += [f"| `{name}` | {job.runner} | {'yes' if name in jobs else 'no'} |" for name, job in CiPlan.JOBS.items()]
        return "\n".join(lines)


if __name__ == "__main__":
    CiPlan.main()
