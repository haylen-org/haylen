import re
from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class SilencedWarningsTest:
    """Nothing silences a warning or a lint of the code of the repository: a parameter without use has no name, a value without use is not made, and only the marks that the tables of `docs/tools/build.md` list stay where they are."""

    # The marks that silence a warning of a compiler or a lint: an attribute of an unused name, a C cast that discards a value, a discard of a plain name, a pragma of the diagnostics, a comment of clang-tidy, a suppression of Java, Kotlin or Android lint, an ignored finding of Android lint in XML, a comment of SwiftLint, ESLint or TypeScript and a directive of ShellCheck.
    MARKS: ClassVar[dict[str, re.Pattern[str]]] = {
        "maybeUnused": re.compile(r"\[\[maybe_unused\]\]"),
        "voidCast": re.compile(r"(?:^|[^\w)\]>+\-^\s])[ \t]*\(void\)\s*(?=[A-Za-z_*&(:])", re.MULTILINE),
        "discardedName": re.compile(r"static_cast<void>\(\s*[A-Za-z_]\w*\s*\)"),
        "pragma": re.compile(r"#\s*pragma\s+(?:clang\s+diagnostic|GCC\s+diagnostic|warning)\b"),
        "noLint": re.compile(r"\bNOLINT"),
        "suppress": re.compile(r"@Suppress(?:Warnings|Lint)?\s*\("),
        "lintIgnore": re.compile(r"\btools:ignore\s*="),
        "swiftLint": re.compile(r"swiftlint\s*:\s*disable"),
        "esLint": re.compile(r"eslint-disable|@ts-(?:ignore|expect-error|nocheck)"),
        "shellCheck": re.compile(r"shellcheck\s+disable"),
    }
    # The flags and the defines of a build that turn a warning of a compiler off.
    FLAG = re.compile(r"(?<![\w-])(?:-Wno-(?!error\b)[a-z]|-w(?=[\s)])|[/-]wd\d{4}\b|[/-]W0\b)|\b_SILENCE_\w+|\b_(?:CRT_SECURE|CRT_NONSTDC|SCL_SECURE|WINSOCK_DEPRECATED)_NO_\w+")
    BUILDS = ("CMakeLists.txt", "*/CMakeLists.txt", "*.cmake", "*.gradle", "*.gradle.kts", "*.yml", "tools/haylen/*.py", "tools/haylen/*.json")
    SOURCES = ("*.c", "*.h", "*.cpp", "*.hpp", "*.m", "*.mm", "*.java", "*.kt", "*.kts", "*.swift", "*.js", "*.mjs", "*.ts", "*.sh", "*.xml", "*.in")
    # C11 names every parameter of a function definition, so the C plugins of the tests discard a parameter without use with a cast.
    C_SOURCES = (".c",)
    # The marks that the tables of `docs/tools/build.md` list, with their count in each file: the switches that turn the warnings of a dependency off, the define for the deprecated functions of libdatachannel, the warning C4702 of MSVC around the headers of Clipper2, the deprecated calls of the Android SDK that the SDK offers no replacement for, and the exported services of the plugins of the samples that the car host of Android or Google Play services bind to.
    LISTED: ClassVar[dict[tuple[str, str], int]] = {
        ("engine/cmake/haylen-warnings.cmake", "flag"): 2,
        ("engine/cmake/haylen-dependencies.cmake", "flag"): 1,
        ("engine/src/math/Clipper2.hpp", "pragma"): 3,
        ("engine/platform/android/haylen/src/main/java/dev/haylen/HaylenActivity.java", "suppress"): 1,
        ("engine/platform/android/haylen/src/main/java/dev/haylen/HaylenGamepads.java", "suppress"): 1,
        ("engine/platform/android/haylen/src/main/java/dev/haylen/HaylenRuntimeRequirements.java", "suppress"): 2,
        ("samples/tests/plugins/native-demo/android/src/main/kotlin/com/haylen/plugins/nativedemo/NativeDemoDevice.kt", "suppress"): 1,
        ("samples/apps/music-streaming/plugins/music-car/android/src/main/AndroidManifest.xml", "lintIgnore"): 1,
        ("samples/apps/ride-hailing/plugins/rides-car/android/src/main/AndroidManifest.xml", "lintIgnore"): 1,
        ("samples/apps/smart-home/plugins/home-watch/android/src/main/AndroidManifest.xml", "lintIgnore"): 1,
    }

    @staticmethod
    def marks(name: str, source: str) -> dict[str, list[int]]:
        """The lines of each kind of mark of a source."""
        found = {}
        for kind, pattern in SilencedWarningsTest.MARKS.items():
            if kind == "voidCast" and name.endswith(SilencedWarningsTest.C_SOURCES):
                continue
            lines = [source.count("\n", 0, match.end()) + 1 for match in pattern.finditer(source)]
            if lines:
                found[kind] = lines
        return found

    def test_nothing_silences_a_warning_outside_the_tables_of_the_build_guide(self):
        wrong = []
        for name in TrackedFiles.names(*SilencedWarningsTest.SOURCES):
            if name.startswith("engine/cmake/patches/"):
                continue
            for kind, lines in SilencedWarningsTest.marks(name, (Repository.ROOT / name).read_text(encoding="utf-8")).items():
                if SilencedWarningsTest.LISTED.get((name, kind)) != len(lines):
                    wrong.extend(f"{name}:{line}: {kind}" for line in lines)
        for name in TrackedFiles.names(*SilencedWarningsTest.BUILDS):
            source = (Repository.ROOT / name).read_text(encoding="utf-8")
            lines = [source.count("\n", 0, match.start()) + 1 for match in SilencedWarningsTest.FLAG.finditer(source)]
            if len(lines) != SilencedWarningsTest.LISTED.get((name, "flag"), 0):
                wrong.extend(f"{name}:{line}: flag" for line in lines)
        assert wrong == []
