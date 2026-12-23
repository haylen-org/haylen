import re
from functools import cache
from typing import ClassVar

from tests.support.callback_entries import CallbackEntries
from tests.support.engine_sources import EngineSources
from tests.support.exported_entries import ExportedEntries


class BoundaryEntriesTest:
    """Every entry that code of another language calls runs through the one guard of the entries, `platform::BoundaryGuard`, so no C++ exception crosses into a language that cannot carry it: the body of each function of the engine with C linkage, the JNI functions, the functions that the page calls and the entry points of the platforms, is one call of its class through the guard, and so is the body of every callback that the engine hands to a C library or a system, while the functions of the tables of the plugin contract run through `core::ContractGuard`, which answers a failure as the result of the call. The JNI functions and their registration live in the one file of the exports of Android, and the calls into Java in the bridge to Java alone."""

    EXPORTS = "engine/src/runtime/android/JniExports.cpp"
    JAVA_CALLS = "engine/src/runtime/android/Jni.cpp"
    JNI_FUNCTION = re.compile(r"\bJava_\w+\s*\(|\bRegisterNatives\b")
    JAVA_CALL = re.compile(r"(?:->|\.)(?:Call\w*Method\w*|NewObject\w*)\s*\(")
    # The callbacks with the signature of a C callback that C++ code calls, with the reason.
    OUTSIDE: ClassVar[dict[str, str]] = {
        "Library::allocate": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library::allocateAligned": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library::reallocate": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library::release": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library::releaseAligned": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "TypesService::invokeEntry": "The type registry of the engine, C++ that carries the errors of the plugin of the type to the tween, the inspector or the plugin that reached the object, calls it.",
        "TypesService::readEntry": "The type registry of the engine, C++ that carries the errors of the plugin of the type to the tween, the inspector or the plugin that reached the object, calls it.",
        "TypesService::validityEntry": "The type registry of the engine, C++ that carries the errors of the plugin of the type to the tween, the inspector or the plugin that reached the object, calls it.",
        "SignalHandlers::handleSignal": "A handler of a fatal signal runs only what a signal handler may run, which logging is not.",
    }

    @staticmethod
    def sources() -> dict[str, str]:
        """The sources of the engine and of its Lua layer, without the tests, whose fuzzers and native test library stand for code outside the engine."""
        return {name: text for name, text in EngineSources.read().items() if name.startswith(("engine/src/", "engine/lua/src/"))}

    @staticmethod
    @cache
    def callbacks() -> CallbackEntries:
        """The scan of the callbacks of the engine, which its tests share."""
        return CallbackEntries({name: text for name, text in EngineSources.read().items() if name.startswith(("engine/src/", "engine/include/"))})

    def test_every_entry_of_the_engine_forwards_through_the_guard(self):
        problems = []
        for name, text in BoundaryEntriesTest.sources().items():
            problems += [f"{name}: {problem}." for problem in ExportedEntries.problems(text)]
        assert problems == []

    def test_every_callback_of_c_runs_through_the_guard(self):
        assert BoundaryEntriesTest.callbacks().problems(BoundaryEntriesTest.OUTSIDE) == []

    def test_the_callbacks_of_c_are_found(self):
        found = {CallbackEntries.display(callback) for callback in BoundaryEntriesTest.callbacks().c_callbacks()}
        assert {"Device::onData", "Runtime::onIterate", "Desktop::windowProcedure", "Network::changed", "ContactFilter2D::preSolve", *BoundaryEntriesTest.OUTSIDE} <= found

    def test_the_callback_scan_finds_what_the_rule_forbids(self):
        header = """
            class Sound final {
              private:
                static int read(void* source, float* frames, int count);
                static void stop(void* source);
                static bool isLater(int first, int second);
                static int seek(void* source, int frame);
                static SDL_DisplayID findDisplay(const Display& display);
            };
        """
        source = """
            void Sound::start() {
                configure(&Sound::read, &Sound::stop, &seek);
                std::sort(values.begin(), values.end(), &isLater);
                follow(&findDisplay);
                query(world, [](int shape, void* context) { return true; });
            }

            int Sound::read(void* source, float* frames, int count) {
                return platform::BoundaryGuard::runRealtime(__func__, -1, [&] { return fill(source, frames, count); });
            }

            void Sound::stop(void* source) {
                release(source);
            }

            int Sound::seek(void* source, int frame) {
                const int clamped = clamp(frame);
                return platform::BoundaryGuard::run(__func__, -1, [&] { return move(source, clamped); });
            }

            bool Sound::isLater(int first, int second) {
                return first > second;
            }

            SDL_DisplayID Sound::findDisplay(const Display& display) {
                return locate(display);
            }
        """
        entries = CallbackEntries({"engine/src/audio/Sound.hpp": header, "engine/src/audio/Sound.cpp": source})
        assert set(entries.c_callbacks()) == {"Sound::read", "Sound::stop", "Sound::seek"}
        assert entries.problems({}) == [
            'the callback "Sound::seek" of engine/src/audio/Sound.cpp does not run its body through the guard',
            'the callback "Sound::stop" of engine/src/audio/Sound.cpp does not run its body through the guard',
            "engine/src/audio/Sound.cpp hands a lambda to a C interface instead of a static member function",
        ]

    def test_the_callback_scan_keeps_classes_of_one_name_in_their_namespaces(self):
        linux = """
            namespace haylen::platform::linux {
            class Battery final {
                static void report(void* proxy);
            };
            void Battery::start() {
                watch(&Battery::report);
            }
            void Battery::report(void* proxy) {
                BoundaryGuard::run(__func__, [&] { read(proxy); });
            }
            }
        """
        apple = """
            namespace haylen::platform::apple {
            class Battery final {
                static void report();
            };
            void Battery::report() {
                publish();
            }
            }
        """
        entries = CallbackEntries({"engine/src/runtime/linux/Battery.cpp": linux, "engine/src/runtime/apple/Battery.mm": apple})
        assert set(entries.c_callbacks()) == {"haylen::platform::linux::Battery::report"}
        assert entries.problems({}) == []

    def test_the_engine_has_entries_to_check(self):
        names = {entry for text in BoundaryEntriesTest.sources().values() for entry, _ in ExportedEntries.definitions(text)}
        assert {"JNI_OnLoad", "Java_dev_haylen_HaylenBridge_nativeEmit", "haylen_web_emit", "haylen_worker_key", "haylen_main", "GameActivity_onCreate"} <= names

    def test_the_jni_functions_live_in_the_file_of_the_exports(self):
        elsewhere = [name for name, text in BoundaryEntriesTest.sources().items() if name != BoundaryEntriesTest.EXPORTS and BoundaryEntriesTest.JNI_FUNCTION.search(text)]
        assert elsewhere == []

    def test_only_the_pieces_of_jni_call_into_java(self):
        elsewhere = [name for name, text in BoundaryEntriesTest.sources().items() if name != BoundaryEntriesTest.JAVA_CALLS and BoundaryEntriesTest.JAVA_CALL.search(text)]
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
