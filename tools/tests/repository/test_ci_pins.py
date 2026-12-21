import re
import tomllib
from collections import Counter
from pathlib import Path

from haylen.core.repository import Repository
from haylen.platforms.apple.xcodegen import XcodeGen
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.emscripten import Emscripten
from haylen.toolchains.gradle import Gradle


class CiPinsTest:
    """Every version that CI pins is written in one place, so a new release changes one line, and CI repeats no version that the tooling pins, which it takes from the tooling instead."""

    GITHUB = Repository.ROOT / ".github"
    PROJECT = Repository.ROOT / "pyproject.toml"
    VERSION = re.compile(r"\d+(?:\.\d+)+")
    SUFFIXES = (".yml", ".sh", ".py", ".config")
    PIN = re.compile(r"==(?P<version>[0-9.]+)")
    # The seconds of a wait between two polls, which no release names.
    DURATION = re.compile(r"\bsleep\s+[0-9.]+")

    @staticmethod
    def files() -> list[Path]:
        files = [*CiPinsTest.GITHUB.glob("workflows/*.yml"), *CiPinsTest.GITHUB.glob("actions/*/*")]
        return sorted(path for path in files if path.suffix in CiPinsTest.SUFFIXES)

    @staticmethod
    def read_versions() -> Counter[str]:
        versions: Counter[str] = Counter()
        for path in CiPinsTest.files():
            for line in path.read_text(encoding="utf-8").splitlines():
                versions.update(CiPinsTest.versions_of(line))
        return versions

    @staticmethod
    def versions_of(line: str) -> list[str]:
        """The versions that a line of CI writes, without the comments, the pins of actions and the waits between polls."""
        text = line.strip()
        if text.startswith(("#", "uses:", "- uses:")):
            return []
        return CiPinsTest.VERSION.findall(CiPinsTest.DURATION.sub("", text))

    @staticmethod
    def tooling_pins() -> set[str]:
        groups = tomllib.loads(CiPinsTest.PROJECT.read_text(encoding="utf-8"))["dependency-groups"]
        development = {pin["version"] for entry in groups["dev"] for pin in CiPinsTest.PIN.finditer(entry)}
        return {AndroidNdk.VERSION, Emscripten.VERSION, Gradle.VERSION, XcodeGen.VERSION, *development}

    def test_every_version_of_ci_is_written_once(self):
        versions = CiPinsTest.read_versions()

        repeated = sorted(version for version, count in versions.items() if count > 1)
        assert not repeated, f"CI writes these versions in more than one place, so give each one variable or input: {', '.join(repeated)}."

    def test_ci_repeats_no_version_that_the_tooling_pins(self):
        versions = CiPinsTest.read_versions()

        repeated = sorted(set(versions) & CiPinsTest.tooling_pins())
        assert not repeated, f"CI repeats these versions that the tooling pins, so take them from the tooling: {', '.join(repeated)}."

    def test_reads_the_versions_of_a_line_but_not_the_wait_of_a_poll(self):
        assert CiPinsTest.versions_of("  sudo apt-get install clang-21=21.1.8 && sleep 0.1") == ["21.1.8"]
        assert CiPinsTest.versions_of("- uses: actions/checkout@v6.0.1") == []
