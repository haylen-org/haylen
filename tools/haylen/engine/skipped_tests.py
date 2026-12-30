import tempfile
import xml.etree.ElementTree
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext


@dataclass(frozen=True)
class SkippedTests:
    """The tests that a run skipped, in one group for each sentence that they gave, read from the results that the programs of the tests write as XML. GoogleTest counts a skipped test as no failure, and CTest a suite that skipped whole as passed, so the end of a run names them."""

    @dataclass(frozen=True)
    class Group:
        """The tests that skipped with one sentence, and whether they skipped since the machine lacks a package of its system, which `test::MissingPackage` marks, and not for a limit of the platform."""

        reason: str
        missing_package: bool
        tests: tuple[str, ...]

    # The variable that names the folder into which each test program of a machine writes its results, and the file that a test app and a page write theirs into.
    VARIABLE = "HAYLEN_TEST_RESULTS"
    RESULTS = "results.xml"
    MISSING_PACKAGE = "missingPackage"

    groups: tuple[Group, ...]

    @staticmethod
    def read(folder: Path) -> SkippedTests:
        """Reads every file of results in a folder."""
        tests: dict[tuple[str, bool], list[str]] = {}
        for file in sorted(folder.glob("*.xml")):
            for case in xml.etree.ElementTree.parse(file).iter("testcase"):
                skipped = case.find("skipped")
                if skipped is None:
                    continue
                # GoogleTest writes the place of the skip in the code into the first line, before the sentence.
                reason = skipped.get("message", "").partition("\n")[2].strip()
                missing = any(entry.get("name") == SkippedTests.MISSING_PACKAGE for entry in case.iter("property"))
                tests.setdefault((reason, missing), []).append(f"{case.get('classname')}.{case.get('name')}")
        # The missing packages come first, since a person can do something about them.
        order = sorted(tests, key=lambda key: (not key[1], key[0]))
        return SkippedTests(tuple(SkippedTests.Group(reason, missing, tuple(sorted(tests[reason, missing]))) for reason, missing in order))

    @staticmethod
    def run(context: ToolingContext, command: Sequence[object], environment: Mapping[str, str], cwd: Path = Repository.ROOT) -> SkippedTests:
        """Runs the tests of this machine and shows the ones that skipped, also when others failed."""
        with tempfile.TemporaryDirectory() as folder:
            try:
                context.process.run(command, cwd=cwd, env={**environment, SkippedTests.VARIABLE: folder}, stream=True)
            finally:
                skipped = SkippedTests.read(Path(folder))
                skipped.show(context.terminal)
        return skipped

    def show(self, terminal: Terminal) -> None:
        if not self.groups:
            return
        terminal.group("Skipped tests", sum(len(group.tests) for group in self.groups))
        for group in self.groups:
            names = ", ".join(f'"{test}"' for test in group.tests)
            terminal.item(Terminal.Sign.WARNING if group.missing_package else Terminal.Sign.IDLE, f"{group.reason} Skipped {names}.")

    def describe(self) -> list[dict[str, object]]:
        return [{"reason": group.reason, "missingPackage": group.missing_package, "tests": list(group.tests)} for group in self.groups]

    @staticmethod
    def require_packages(described: Sequence[Mapping[str, object]]) -> None:
        """Fails when a test of a described run skipped since the machine lacks a package."""
        missing = [test for group in described if group["missingPackage"] for test in group["tests"]]
        if missing:
            names = ", ".join(f'"{test}"' for test in missing)
            raise BuildError(
                f"This machine lacks packages that {len(missing)} of the tests need, so they skipped: {names}. Their sentences above name what is missing, and `docs/tools/hardware-testing.md` lists the packages of every check. Install them and run the tests again."
            )
