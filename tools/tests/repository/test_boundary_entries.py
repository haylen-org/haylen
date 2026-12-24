import re
from functools import cache
from typing import ClassVar

from tests.support.callback_entries import CallbackEntries
from tests.support.engine_sources import EngineSources
from tests.support.exported_entries import ExportedEntries


class BoundaryEntriesTest:
    """Every entry that code of another language calls runs through the one guard of the entries, `platform::BoundaryGuard`, so no C++ exception crosses into a language that cannot carry it: the body of each function of the engine with C linkage, the JNI functions, the functions that the page calls and the entry points of the platforms, is one call of its class through the guard, and so is the body of every callback that the engine hands to a C library or a system, while the functions of the tables of the plugin contract run through `core::ContractGuard` and its callbacks through `core::ContractCallback::run`, which answer a failure as the result of the call. The JNI functions and their registration live in the one file of the exports of Android, and the calls into Java in the bridge to Java alone."""

    EXPORTS = "engine/src/runtime/android/JniExports.cpp"
    JAVA_CALLS = "engine/src/runtime/android/Jni.cpp"
    JNI_FUNCTION = re.compile(r"\bJava_\w+\s*\(|\bRegisterNatives\b")
    JAVA_CALL = re.compile(r"(?:->|\.)(?:Call\w*Method\w*|NewObject\w*)\s*\(")
    # The callbacks with the signature of a C callback that C++ code calls, with the reason.
    OUTSIDE: ClassVar[dict[str, str]] = {
        "Library3D::allocate": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library3D::allocateAligned": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library3D::reallocate": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library3D::release": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
        "Library3D::releaseAligned": "Jolt Physics, a library of C++, calls its allocation hooks, which throw nothing.",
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
        sources = BoundaryEntriesTest.sources()
        assert any(ExportedEntries.definitions(text) for text in sources.values()), "The scan finds no entry of the engine."
        problems = [f"{name}: {problem}." for name, text in sources.items() for problem in ExportedEntries.problems(text)]
        assert problems == []

    def test_every_callback_of_c_runs_through_the_guard(self):
        callbacks = BoundaryEntriesTest.callbacks()
        assert callbacks.c_callbacks(), "The scan finds no callback of C."
        assert callbacks.problems(BoundaryEntriesTest.OUTSIDE) == []

    def test_the_jni_functions_live_in_the_file_of_the_exports(self):
        assert [name for name, text in BoundaryEntriesTest.sources().items() if BoundaryEntriesTest.JNI_FUNCTION.search(text)] == [BoundaryEntriesTest.EXPORTS]

    def test_only_the_pieces_of_jni_call_into_java(self):
        assert [name for name, text in BoundaryEntriesTest.sources().items() if BoundaryEntriesTest.JAVA_CALL.search(text)] == [BoundaryEntriesTest.JAVA_CALLS]
