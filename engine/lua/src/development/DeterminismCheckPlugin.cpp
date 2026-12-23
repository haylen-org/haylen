#include "development/DeterminismCheckPlugin.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "runtime/Config.hpp"

namespace haylen::lua::development {

const std::array<DeterminismCheckPlugin::Source, 6> DeterminismCheckPlugin::kSources{{
    {.library = "os", .function = "time", .action = "calls \"os.time\", which reads the clock of this machine", .advice = "Count the steps and the seconds of the simulation instead."},
    {.library = "os", .function = "clock", .action = "calls \"os.clock\", which reads the time of the processor of this machine", .advice = "Count the steps and the seconds of the simulation instead."},
    {.library = "os", .function = "date", .action = "calls \"os.date\", which reads the clock and the time zone of this machine", .advice = "Count the steps and the seconds of the simulation instead."},
    {.library = "math", .function = "random", .action = "calls \"math.random\", whose generator no snapshot holds", .advice = "Draw from a generator of \"m.random\" that joins the snapshots instead."},
    {.library = "math", .function = "randomseed", .action = "calls \"math.randomseed\", whose generator no snapshot holds", .advice = "Draw from a generator of \"m.random\" that joins the snapshots instead."},
    {.library = nullptr, .function = "pairs", .action = "iterates with \"pairs\" over a table whose keys include tables, functions or userdata, whose order follows the memory addresses of this machine", .advice = "Iterate those keys by a sorted list or an array instead.", .checksKeys = true},
}};

const DeterminismCheckPlugin::Source DeterminismCheckPlugin::kStringKeys{.library = nullptr, .function = "pairs", .action = "iterates with \"pairs\" over string keys, whose order follows the seed of the hashes of strings that each Lua state takes", .advice = "Set the seed in \"lua.hashSeed\" of \"haylen.json\" or iterate a sorted list of the keys instead."};

void DeterminismCheckPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("haylen.lua.determinism-check");
    definition.setName("Lua determinism check");
    definition.provide(*this);
}

// The script plugin starts first, so the functions are wrapped before the code of the app runs. The places that already warned live in a table that every wrapper shares.
void DeterminismCheckPlugin::start(haylen::core::Engine& engine) {
    if (engine.getDevelopmentSession() == nullptr) {
        return;
    }

    const lua::ScriptPlugin& scripts = engine.getService<lua::ScriptPlugin>();
    const bool seeded = scripts.getConfig().hashSeed.has_value();
    lua_State* L = scripts.getState();
    lua_newtable(L);
    const int warned = lua_gettop(L);
    for (std::size_t index = 0; index < kSources.size(); ++index) {
        wrap(L, index, engine.getSnapshots(), warned, seeded);
    }

    lua_pop(L, 1);
}

// Replaces the function with a closure that checks the call and then calls the function with the same arguments. A library that the app does not have, such as one that native access left out, stays as it is.
void DeterminismCheckPlugin::wrap(lua_State* L, std::size_t index, haylen::core::Snapshots& snapshots, int warned, bool seeded) {
    const Source& source = kSources[index];
    if (source.library == nullptr) {
        lua_pushglobaltable(L);
    } else if (lua_getglobal(L, source.library) != LUA_TTABLE) {
        lua_pop(L, 1);
        return;
    }

    const int library = lua_gettop(L);
    if (lua_getfield(L, library, source.function) != LUA_TFUNCTION) {
        lua_pop(L, 2);
        return;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(index));
    lua_pushlightuserdata(L, &snapshots);
    lua_pushvalue(L, warned);
    lua_pushboolean(L, seeded ? 1 : 0);
    lua_pushcclosure(L, &check, 5);
    lua_setfield(L, library, source.function);
    lua_pop(L, 1);
}

int DeterminismCheckPlugin::check(lua_State* L) {
    Binding::guarded(L, [L] { return warnOfCall(L); });

    const int arguments = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_callk(L, arguments, LUA_MULTRET, 0, &returnAll);
    return returnAll(L, LUA_OK, 0);
}

// Warns of a call that a simulation makes to a function whose answer another machine may not share.
int DeterminismCheckPlugin::warnOfCall(lua_State* L) {
    const Source& source = kSources[static_cast<std::size_t>(lua_tointeger(L, lua_upvalueindex(2)))];
    const auto* snapshots = static_cast<const haylen::core::Snapshots*>(lua_touserdata(L, lua_upvalueindex(3)));
    if (snapshots->isSimulating()) {
        const Source* cause = findCause(L, source, lua_toboolean(L, lua_upvalueindex(5)) != 0);
        if (cause != nullptr) {
            warnOnce(L, *cause);
        }
    }

    return 0;
}

// The function may yield, such as the `__pairs` of a table that waits, so the call goes on in this continuation and returns everything the function returned.
int DeterminismCheckPlugin::returnAll(lua_State* L, int, lua_KContext) {
    return lua_gettop(L);
}

// A table with a single key visits it alike everywhere, and string keys visit in the same order on every machine once the app sets the seed of their hashes.
const DeterminismCheckPlugin::Source* DeterminismCheckPlugin::findCause(lua_State* L, const Source& source, bool seeded) {
    if (!source.checksKeys) {
        return &source;
    }

    const Keys keys = readKeys(L, 1);
    if (keys.addresses) {
        return &source;
    }

    return keys.strings && !seeded ? &kStringKeys : nullptr;
}

// The place is the file and line of the code that called, and a call from native code, which has no line, warns nothing.
void DeterminismCheckPlugin::warnOnce(lua_State* L, const Source& source) {
    luaL_where(L, 1);
    std::string place = lua_tostring(L, -1);
    lua_pop(L, 1);
    if (place.empty()) {
        return;
    }

    place.resize(place.size() - std::string_view(": ").size());
    const std::string key = place + " " + source.function;
    if (lua_getfield(L, lua_upvalueindex(4), key.c_str()) != LUA_TNIL) {
        lua_pop(L, 1);
        return;
    }

    lua_pop(L, 1);
    lua_pushboolean(L, 1);
    lua_setfield(L, lua_upvalueindex(4), key.c_str());
    haylen::core::Log::warning("The step of the simulation at \"{}\" {}, so the players of a match reach different states. {}", place, source.action, source.advice);
}

DeterminismCheckPlugin::Keys DeterminismCheckPlugin::readKeys(lua_State* L, int index) {
    Keys keys;
    if (lua_type(L, index) != LUA_TTABLE) {
        return keys;
    }

    std::size_t count = 0;
    bool strings = false;
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        const int type = lua_type(L, -2);
        lua_pop(L, 1);
        ++count;
        strings = strings || type == LUA_TSTRING;
        if (type == LUA_TTABLE || type == LUA_TFUNCTION || type == LUA_TUSERDATA || type == LUA_TLIGHTUSERDATA || type == LUA_TTHREAD) {
            lua_pop(L, 1);
            keys.addresses = true;
            return keys;
        }
    }

    keys.strings = strings && count > 1;
    return keys;
}

} // namespace haylen::lua::development
