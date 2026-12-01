import re

from tests.support.engine_sources import EngineSources
from tests.support.exported_entries import ExportedEntries


class BoundaryEntriesTest:
    """Every entry that code of another language calls runs through the one guard of the entries, `platform::BoundaryGuard`, so no C++ exception crosses into a language that cannot carry it: the body of each function of the engine with C linkage, the JNI functions, the functions that the page calls and the entry points of the platforms, is one call of its class through the guard. The JNI functions and their registration live in the one file of the exports of Android, and the calls into Java in the bridge to Java alone."""

    EXPORTS = "engine/src/platform/android/AndroidJniExports.cpp"
    JAVA_BRIDGE = "engine/src/platform/android/JavaBridge.cpp"
    JNI_FUNCTION = re.compile(r"\bJava_\w+\s*\(|\bRegisterNatives\b")
    JAVA_CALL = re.compile(r"(?:->|\.)(?:Call\w*Method\w*|NewObject\w*)\s*\(")

    @staticmethod
    def sources() -> dict[str, str]:
        """The sources of the engine and of its Lua layer, without the tests, whose fuzzers and native test library stand for code outside the engine."""
        return {name: text for name, text in EngineSources.read().items() if name.startswith(("engine/src/", "engine/lua/src/"))}

    def test_every_entry_of_the_engine_forwards_through_the_guard(self):
        problems = []
        for name, text in BoundaryEntriesTest.sources().items():
            problems += [f"{name}: {problem}." for problem in ExportedEntries.problems(text)]
        assert problems == []

    def test_the_engine_has_entries_to_check(self):
        names = {entry for text in BoundaryEntriesTest.sources().values() for entry, _ in ExportedEntries.definitions(text)}
        assert {"JNI_OnLoad", "Java_dev_haylen_HaylenBridge_nativeEmit", "haylen_web_emit", "haylen_worker_key", "haylen_main", "GameActivity_onCreate"} <= names

    def test_the_jni_functions_live_in_the_file_of_the_exports(self):
        elsewhere = [name for name, text in BoundaryEntriesTest.sources().items() if name != BoundaryEntriesTest.EXPORTS and BoundaryEntriesTest.JNI_FUNCTION.search(text)]
        assert elsewhere == []

    def test_only_the_bridge_to_java_calls_into_java(self):
        elsewhere = [name for name, text in BoundaryEntriesTest.sources().items() if name != BoundaryEntriesTest.JAVA_BRIDGE and BoundaryEntriesTest.JAVA_CALL.search(text)]
        assert elsewhere == []

    def test_the_scan_finds_what_the_rule_forbids(self):
        source = """
            extern "C" {
            // A comment that names haylen_fake(int value) { return value; } declares nothing.
            void kept(int value) {
                haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Relay::receive(value, {.retain = value == 1}); });
            }

            int answered(const char* text) {
                return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Page::edit(text); });
            }

            void unguarded(int value) {
                haylen::platform::Relay::receive(value);
            }

            void named(int value) {
                haylen::platform::BoundaryGuard::run("named", [&] { haylen::platform::Relay::receive(value); });
            }

            void working(int count) {
                haylen::platform::BoundaryGuard::run(__func__, [&] {
                    std::vector<int> values(count);
                    haylen::platform::Relay::receive(values);
                });
            }

            void branching(int value) {
                haylen::platform::BoundaryGuard::run(__func__, [&] { if (value > 0) { haylen::platform::Relay::receive(value); } });
            }

            unsigned long exported = 0;
            }

            extern "C" int haylen_main(int argc, char* argv[]) {
                return run(argc, argv);
            }
        """
        assert ExportedEntries.problems(source) == [
            'the function "unguarded" does not run its body through "BoundaryGuard::run" with its name',
            'the function "named" does not run its body through "BoundaryGuard::run" with its name',
            'the function "working" does more than one call through the guard',
            'the function "branching" does more than one call through the guard',
            'the function "haylen_main" does not run its body through "BoundaryGuard::run" with its name',
        ]
