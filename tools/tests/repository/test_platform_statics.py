import re
from pathlib import Path
from typing import ClassVar

from haylen.core.repository import Repository


class PlatformStaticsTest:
    """Every capability of a platform is an instance that holds its state, which the runtime or the process keeps, so no source of the platform folders holds a mutable static, neither a static data member nor a static inside a function. The only ones are the root of the process, which the calls of the system without a data pointer reach the instances through, the states of the guards, which the handlers of fatal signals and realtime threads reach without a lock or the root, and the tables that apps fill before the process starts, which the generated code and the native code of an app write before `main` or `haylen_main`. A static is constant when it is `constexpr`, or `const` itself without a reference, and a constant pointer to a mutable Objective-C class, whose names hold `Mutable`, holds mutable state."""

    FOLDERS = (Repository.ENGINE / "src" / "platform", Repository.ENGINE / "include" / "haylen" / "platform")
    SUFFIXES = frozenset({".h", ".hpp", ".c", ".cpp", ".m", ".mm"})
    # The clients and providers that the contract generator writes keep the descriptions of their types, which the generator owns.
    GENERATED = '// The command "haylen engine contract" generates this file'
    ALLOWED: ClassVar[dict[str, dict[str, str]]] = {
        "engine/src/platform/Process.hpp": {"current": "The root of the process, which the calls of the system without a data pointer reach the instances of the process through."},
        "engine/src/platform/BoundaryGuard.hpp": {
            "realtimeFailure": "The failure of a realtime thread, which the guard keeps without a lock until the frame logs it.",
            "droppedFailures": "The failures of realtime threads that the guard drops while one waits for the frame.",
        },
        "engine/src/platform/CrashGuard.hpp": {
            "contexts": "The context of a report, which a handler of a fatal signal reads without a lock.",
            "path": "The file of a report, which a handler of a fatal signal writes without a lock.",
            "published": "The context that a handler of a fatal signal reads.",
            "installed": "Whether the handlers of fatal signals are installed.",
            "crashing": "Whether a crash is being reported, which drops a crash during the report.",
        },
        "engine/src/platform/posix/PosixCrashHandlers.hpp": {
            "previousActions": "The actions of the fatal signals before the engine, which a handler of a fatal signal goes on to.",
            "alternateStack": "The stack of the handlers of fatal signals, which a stack overflow leaves them.",
        },
        "engine/src/platform/windows/WindowsCrashHandlers.hpp": {"previousFilter": "The filter of unhandled exceptions before the engine, which the filter of the engine goes on to."},
        "engine/src/platform/apple/AppleBridge.hpp": {
            "handlers": "The bridge handlers that an app registers before `haylen_main`.",
            "calls": "The calls of those handlers, which they answer from any thread.",
        },
        "engine/src/platform/native/NativeLibraries.cpp": {"state": "The symbols of the libraries linked into the app, which generated code registers before `main`."},
    }
    STATIC = re.compile(r"^\s*(?:inline\s+)?static\s+(?:inline\s+)?(?!constexpr\b|_assert\b)(?P<declaration>[^;{}]*?)\s*(?P<name>\w+)\s*(?:\[[^\]]*\]\s*)?(?:=[^;]*|\{[^;]*\})?;", re.MULTILINE)
    TEMPLATE = re.compile(r"<[^<>]*>")

    @staticmethod
    def strip(text: str) -> str:
        """The text without comments, strings and template arguments, which may hold parentheses and keywords."""
        text = re.sub(r"//[^\n]*|/\*.*?\*/", "", text, flags=re.DOTALL)
        text = re.sub(r'@?"(?:\\.|[^"\\\n])*"', '""', text)
        while PlatformStaticsTest.TEMPLATE.search(text):
            text = PlatformStaticsTest.TEMPLATE.sub("T", text)
        return text

    @staticmethod
    def is_constant(declaration: str) -> bool:
        """Whether the declaration before the name of a static makes it constant."""
        words = declaration.replace("*", " * ").replace("&", " & ").split()
        if "&" in words:
            return words[0] == "const" or "const" in words[: words.index("&")]
        if "*" in words:
            constant = words[-1] == "const"
            return constant and not any("Mutable" in word for word in words)
        return "const" in words

    @staticmethod
    def find(text: str) -> list[str]:
        """The names of the mutable statics of a source, data members and statics inside functions alike."""
        names = []
        for match in PlatformStaticsTest.STATIC.finditer(PlatformStaticsTest.strip(text)):
            declaration = match.group("declaration")
            if "(" in declaration or not declaration.strip():
                continue
            if not PlatformStaticsTest.is_constant(declaration):
                names.append(match.group("name"))
        return names

    @staticmethod
    def sources() -> list[Path]:
        paths = [path for folder in PlatformStaticsTest.FOLDERS for path in folder.rglob("*") if path.suffix in PlatformStaticsTest.SUFFIXES]
        return sorted(path for path in paths if not path.read_text(encoding="utf-8").startswith(PlatformStaticsTest.GENERATED))

    def test_no_source_of_a_platform_folder_holds_a_mutable_static(self):
        found = []
        for path in PlatformStaticsTest.sources():
            relative = path.relative_to(Repository.ROOT).as_posix()
            allowed = PlatformStaticsTest.ALLOWED.get(relative, {})
            found += [f"{relative}: {name}" for name in PlatformStaticsTest.find(path.read_text(encoding="utf-8")) if name not in allowed]
        assert found == []

    def test_every_allowed_static_exists(self):
        missing = []
        for relative, names in PlatformStaticsTest.ALLOWED.items():
            found = PlatformStaticsTest.find((Repository.ROOT / relative).read_text(encoding="utf-8"))
            missing += [f"{relative}: {name}" for name in names if name not in found]
        assert missing == []

    def test_the_scan_finds_every_kind_of_mutable_static(self):
        source = "\n".join(
            [
                "class A final {",
                "    static int count;",
                "    static std::mutex& mutex;",
                "    static std::map<std::string, int, std::less<>>& table;",
                "    static Displays* running;",
                "    static NSMutableDictionary<NSString*, id>* const handlers;",
                "    static std::atomic<std::uint64_t> next{1};",
                "    inline static std::vector<float> numbers;",
                "    static constexpr int kLimit = 4;",
                "    static const Options kDefaults;",
                "    static NSString* const kActivity;",
                "    static const std::string& kName;",
                "    static void run(int value);",
                "    static std::array<struct sigaction, kSignals.size()>& actions;",
                "};",
                "void A::run(int value) {",
                "    static State& state = *new State();",
                '    static void* const library = dlopen("a", 0);',
                "    static const BOOL declared = YES;",
                "    static_assert(sizeof(int) == 4);",
                "    auto copy = static_cast<long>(value);",
                "}",
            ]
        )
        assert PlatformStaticsTest.find(source) == ["count", "mutex", "table", "running", "handlers", "next", "numbers", "actions", "state"]
