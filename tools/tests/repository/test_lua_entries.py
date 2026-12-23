from typing import ClassVar

from tests.support.engine_sources import EngineSources
from tests.support.lua_entries import LuaEntries


class LuaEntriesTest:
    """Every C++ function that the engine hands to Lua runs under the guard of the bindings, `Binding::guarded`, so a C++ exception always reaches the script as a Lua error with its sentence and never crosses the C frames of Lua."""

    # The entries that no guard covers, with the reason.
    OUTSIDE: ClassVar[dict[str, str]] = {
        f"ClassBuilder::{name}": "Every use of a member of a bound type runs it, so it only finds the entry of the member, which has a guard, and takes a guard itself where the name has no member."
        for name in ("index", "indexWithIntegers", "indexWithNames", "newIndex", "newIndexWithIntegers", "newIndexWithNames")
    }

    @staticmethod
    def sources() -> dict[str, str]:
        return {name: text for name, text in EngineSources.read().items() if name.startswith(("engine/lua/src/", "engine/lua/include/"))}

    def test_every_entry_runs_under_the_guard(self):
        entries = LuaEntries(LuaEntriesTest.sources())
        assert entries.registrations(), "The scan finds no entry of the bindings."
        assert entries.problems(LuaEntriesTest.OUTSIDE) == []
