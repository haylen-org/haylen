import re
from pathlib import Path

from haylen.core.repository import Repository


class CiNamesTest:
    """Every job and step of CI has a short name that is a fixed string, so a skipped job never shows an expression, every job of a platform follows the pattern of its platform and kind, and every workflow and job is named in title case, as the list of GitHub shows them side by side."""

    GITHUB = Repository.ROOT / ".github"
    WORKFLOWS = GITHUB / "workflows"
    JOB = re.compile(r"^  (?P<job>[a-z0-9-]+):$")
    WORKFLOW_NAME = re.compile(r"^name: (?P<name>.+)$", re.MULTILINE)
    JOB_NAME = re.compile(r"^    name: (?P<name>.+)$")
    STEPS = re.compile(r"^(?P<indent> *)steps:$")
    PLATFORM_JOB = re.compile(r"^(linux|windows|macos|web|web-dynamic|android|android-auto|apple|apple-simulator|carplay|visionos)-(sdk|tests|apps|gpu|ui)$")
    ENGINE_JOBS = ("checks", "sanitizers", "gcc", "tidy", "test-project", "fuzz", "port")
    EXPRESSION = "${{"
    # The names that keep the spelling of their brand, which starts with a lowercase letter.
    BRANDS = ("iOS", "macOS", "tvOS", "visionOS")
    # The small words that a title keeps in lowercase unless they start it.
    SMALL_WORDS = ("a", "an", "and", "for", "in", "of", "on", "or", "the", "to", "with")

    @staticmethod
    def files() -> list[Path]:
        return [*sorted(CiNamesTest.WORKFLOWS.glob("*.yml")), *sorted(CiNamesTest.GITHUB.glob("actions/*/action.yml"))]

    @staticmethod
    def read_jobs() -> dict[str, str | None]:
        """The name of each job of every workflow by its workflow and its id."""
        jobs: dict[str, str | None] = {}
        for path in sorted(CiNamesTest.WORKFLOWS.glob("*.yml")):
            inside_jobs = False
            job = None
            for line in path.read_text(encoding="utf-8").splitlines():
                if line == "jobs:":
                    inside_jobs = True
                    continue
                if not inside_jobs:
                    continue
                started = CiNamesTest.JOB.match(line)
                if started:
                    job = f"{path.name}, {started['job']}"
                    jobs[job] = None
                    continue
                named = CiNamesTest.JOB_NAME.match(line)
                if named and job:
                    jobs[job] = named["name"]
        return jobs

    @staticmethod
    def is_title(name: str) -> bool:
        """Whether every word of a name starts with a capital letter or a digit, apart from a brand that keeps its spelling and a small word in lowercase after the first word."""
        words = name.split(" ")
        for index, word in enumerate(words):
            if word in CiNamesTest.BRANDS:
                continue
            if word.lower() in CiNamesTest.SMALL_WORDS and index > 0:
                if word != word.lower():
                    return False
                continue
            if not (word[:1].isupper() or word[:1].isdigit()):
                return False
        return True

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

        ids = {job.split(", ")[1] for job in jobs}
        outside = sorted(job for job in ids if job not in CiNamesTest.ENGINE_JOBS and not CiNamesTest.PLATFORM_JOB.match(job))
        assert not outside, f"These jobs of CI are neither jobs of the engine nor named as <platform>-sdk, -tests, -apps, -gpu or -ui: {', '.join(outside)}."

    def test_every_workflow_and_job_is_named_in_title_case(self):
        workflows = {path.name: CiNamesTest.WORKFLOW_NAME.search(path.read_text(encoding="utf-8")) for path in sorted(CiNamesTest.WORKFLOWS.glob("*.yml"))}
        jobs = CiNamesTest.read_jobs()

        unnamed = [name for name, found in workflows.items() if not found]
        assert not unnamed, f"These workflows have no name: {', '.join(unnamed)}."
        names = {**{name: found["name"] for name, found in workflows.items() if found}, **{job: name for job, name in jobs.items() if name}}
        wrong = [f'{owner} "{name}"' for owner, name in names.items() if not CiNamesTest.is_title(name)]
        assert not wrong, f"These workflows and jobs of CI are not named in title case: {'; '.join(wrong)}."

    def test_a_title_keeps_brands_and_small_words(self):
        assert CiNamesTest.is_title("Test Project on Metal")
        assert CiNamesTest.is_title("macOS SDK")
        assert CiNamesTest.is_title("visionOS UI Tests")
        assert not CiNamesTest.is_title("Code checks")
        assert not CiNamesTest.is_title("Test Project On Metal")
