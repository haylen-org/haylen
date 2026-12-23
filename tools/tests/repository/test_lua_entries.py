import re
from typing import ClassVar

from tests.support.engine_sources import EngineSources
from tests.support.lua_entries import LuaEntries
from tests.support.namespace_scope import NamespaceScope


class LuaEntriesTest:
    """Every C++ function that the engine hands to Lua runs under the guard of the bindings, `Binding::guarded`, so a C++ exception always reaches the script as a Lua error with its sentence, and every binding reports a failure as an exception with that sentence, which C++ catches and tests like any other, instead of raising the error of Lua itself. The guard alone calls `luaL_error`, while the checks of the types of arguments stay those of Lua, `luaL_check*` and `luaL_argerror`, which it wraps into its own sentence."""

    GUARD = "engine/lua/include/haylen/lua/Binding.hpp"
    # The entries that no guard covers, with the reason.
    OUTSIDE: ClassVar[dict[str, str]] = {
        f"ClassBuilder::{name}": "Every use of a member of a bound type runs it, so it only finds the entry of the member, which has a guard, and takes a guard itself where the name has no member."
        for name in ("index", "indexWithIntegers", "indexWithNames", "newIndex", "newIndexWithIntegers", "newIndexWithNames")
    }

    @staticmethod
    def sources() -> dict[str, str]:
        return {name: text for name, text in EngineSources.read().items() if name.startswith(("engine/lua/src/", "engine/lua/include/"))}

    def test_every_entry_runs_under_the_guard(self):
        assert LuaEntries(LuaEntriesTest.sources()).problems(LuaEntriesTest.OUTSIDE) == []

    def test_the_entries_of_the_bindings_are_found(self):
        registrations = LuaEntries(LuaEntriesTest.sources()).registrations()
        found = {(LuaEntries.stem(name), function) for name, _, function, _ in registrations}
        expected = {
            ("TiledBinding", "open"),
            ("ExecutionBudget", "runFinalizer"),
            ("ScriptedPageSource", "awaitPage"),
            ("ModulesClientBinding", "add"),
            *(tuple(label.split("::")) for label in LuaEntriesTest.OUTSIDE),
        }
        assert expected <= found

    def test_only_the_guard_raises_the_error_of_lua(self):
        problems = []
        for name, text in LuaEntriesTest.sources().items():
            if name != LuaEntriesTest.GUARD and re.search(r"\bluaL_error\(", NamespaceScope.stripped(text)):
                problems.append(f'{name}: Throw an exception with the sentence instead of calling "luaL_error".')
        assert problems == []

    def test_the_scan_finds_what_the_rule_forbids(self):
        source = """
            namespace haylen::lua::audio {

            int SoundBinding::play(lua_State* L) {
                throw std::runtime_error("The sound was closed.");
            }

            int SoundBinding::stop(lua_State* L) {
                return lua::Binding::guarded(L, [L] { return 0; });
            }

            int SoundBinding::wait(lua_State* L) {
                lua::Binding::guarded(L, [L] { throw std::runtime_error("The sound was closed."); });
                lua_callk(L, 0, 0, 0, &finish);
                return 0;
            }

            int SoundBinding::rest(lua_State* L) {
                if (lua_gettop(L) == 0) {
                    throw std::runtime_error("A rest needs its length.");
                }
                return lua_yield(L, 0);
            }

            int SoundBinding::collectSound(lua_State* L) {
                return 0;
            }

            int SoundBinding::open(lua_State* L) {
                const luaL_Reg functions[] = {{"play", &play}, {"pause", &lua::Binding::native<&play>}, {"stop", &stop}, {"wait", &wait}, {"sleep", &lua::Binding::native<&wait>}, {"rest", &rest}, {nullptr, nullptr}};
                lua::ClassBuilder<Sound>(L).property("volume", &lua::Binding::method<&Sound::play>).meta("__close", &play).install();
                lua_pushcfunction(L, &collectSound);
                return 1;
            }

            void SoundBinding::install(lua_State* L) {
                lua::Binding::preload(L, "haylen.sound", &open);
            }

            }
        """
        assert LuaEntries({"engine/lua/src/audio/SoundBinding.cpp": source}).problems({}) == [
            "engine/lua/src/audio/SoundBinding.cpp: The entry open runs without a guard.",
            "engine/lua/src/audio/SoundBinding.cpp: The entry play runs without a guard.",
            "engine/lua/src/audio/SoundBinding.cpp: The entry rest throws outside a guard.",
            "engine/lua/src/audio/SoundBinding.cpp: The entry wait may yield under the guard that wraps it.",
        ]
