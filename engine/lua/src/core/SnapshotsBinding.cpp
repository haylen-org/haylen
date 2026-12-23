#include "core/SnapshotsBinding.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/ScriptedSnapshotPart.hpp"
#include "core/ScriptedTablePart.hpp"
#include "core/SnapshotParts.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "modules/SnapshotsModule.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::core {

int SnapshotsBinding::addPart(lua_State* L, std::unique_ptr<haylen::core::SnapshotPartProvider> part) {
    const auto name = lua::Stack::read<std::string>(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    SnapshotParts& parts = engine.getService<lua::ScriptPlugin>().getModule<lua::modules::SnapshotsModule>().getParts();
    const std::shared_ptr<haylen::core::Connection::Link> link = parts.add(engine.getSnapshots(), name, std::move(part), listener.lifetime);
    lua::Owners::pushConnection(L, listener, haylen::core::Connection(link));
    return 1;
}

// Adds a part with `snapshots.add(name, part, {owner})`, where the part is a table with the methods `save(step)`, which returns the hash of the state as an integer, `restore(step)` and, optionally, `discard(before)`, or an object whose type keeps its own states, such as a timer scheduler.
int SnapshotsBinding::add(lua_State* L) {
    const auto name = lua::Stack::read<std::string>(L, 1);
    if (lua_type(L, 2) == LUA_TUSERDATA) {
        std::unique_ptr<haylen::core::SnapshotPartProvider> part = lua::SnapshotSubjects::find(L, 2, name);
        luaL_argexpected(L, part != nullptr, 2, "a table of methods or an object that keeps its own states");
        return addPart(L, std::move(part));
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    return addPart(L, std::make_unique<ScriptedSnapshotPart>(L, 2, name));
}

// Marks a plain table as the state of the game with `snapshots.addTable(name, state, {owner})`.
int SnapshotsBinding::addTable(lua_State* L) {
    const auto name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    return addPart(L, std::make_unique<ScriptedTablePart>(L, 2, name));
}

int SnapshotsBinding::save(lua_State* L) {
    const std::uint64_t hash = lua::Runtime::getEngine(L).getSnapshots().save(lua::Stack::read<std::uint64_t>(L, 1));
    lua_pushinteger(L, static_cast<lua_Integer>(hash));
    return 1;
}

int SnapshotsBinding::restore(lua_State* L) {
    lua::Runtime::getEngine(L).getSnapshots().restore(lua::Stack::read<std::uint64_t>(L, 1));
    return 0;
}

int SnapshotsBinding::discard(lua_State* L) {
    lua::Runtime::getEngine(L).getSnapshots().discard(lua::Stack::read<std::uint64_t>(L, 1));
    return 0;
}

int SnapshotsBinding::hasStep(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getSnapshots().hasStep(lua::Stack::read<std::uint64_t>(L, 1)));
    return 1;
}

int SnapshotsBinding::hash(lua_State* L) {
    const std::uint64_t value = lua::Runtime::getEngine(L).getSnapshots().getHash(lua::Stack::read<std::uint64_t>(L, 1));
    lua_pushinteger(L, static_cast<lua_Integer>(value));
    return 1;
}

// Returns the hash of every part in a step with `snapshots.hashes(step)`, a list of `{name, hash}` in the order of the names.
int SnapshotsBinding::hashes(lua_State* L) {
    const std::span<const haylen::core::Snapshots::PartHash> parts = lua::Runtime::getEngine(L).getSnapshots().getHashes(lua::Stack::read<std::uint64_t>(L, 1));
    lua_createtable(L, static_cast<int>(parts.size()), 0);
    lua_Integer place = 1;
    for (const haylen::core::Snapshots::PartHash& part : parts) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, part.name);
        lua_setfield(L, -2, "name");
        lua_pushinteger(L, static_cast<lua_Integer>(part.hash));
        lua_setfield(L, -2, "hash");
        lua_rawseti(L, -2, place++);
    }

    return 1;
}

// Compares a step with the hashes that another machine sent with `snapshots.compare(step, hashes)`, where the hashes are the list that `hashes` returns there, and returns `nil` when every part agrees or the report `{step, parts}`, whose parts are `{name, hash, remoteHash}` with `nil` for a side that has no part of the name.
int SnapshotsBinding::compare(lua_State* L) {
    const auto step = lua::Stack::read<std::uint64_t>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<haylen::core::Snapshots::PartHash> remote;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, 2, place);
        luaL_argexpected(L, lua_istable(L, -1), 2, "a list of tables with a name and a hash");
        lua_getfield(L, -1, "name");
        lua_getfield(L, -2, "hash");
        luaL_argexpected(L, lua_type(L, -2) == LUA_TSTRING && lua_isinteger(L, -1), 2, "a list of tables with a name and a hash");
        remote.push_back({.name = lua::Stack::read<std::string>(L, -2), .hash = static_cast<std::uint64_t>(lua_tointeger(L, -1))});
        lua_pop(L, 3);
    }

    const std::optional<haylen::core::Snapshots::Desync> desync = lua::Runtime::getEngine(L).getSnapshots().compare(step, remote);
    if (!desync) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua_pushinteger(L, static_cast<lua_Integer>(desync->step));
    lua_setfield(L, -2, "step");
    lua_createtable(L, static_cast<int>(desync->parts.size()), 0);
    lua_Integer place = 1;
    for (const haylen::core::Snapshots::Difference& difference : desync->parts) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, difference.name);
        lua_setfield(L, -2, "name");
        if (difference.local) {
            lua_pushinteger(L, static_cast<lua_Integer>(*difference.local));
            lua_setfield(L, -2, "hash");
        }

        if (difference.remote) {
            lua_pushinteger(L, static_cast<lua_Integer>(*difference.remote));
            lua_setfield(L, -2, "remoteHash");
        }

        lua_rawseti(L, -2, place++);
    }

    lua_setfield(L, -2, "parts");
    return 1;
}

int SnapshotsBinding::setResimulating(lua_State* L) {
    lua::Runtime::getEngine(L).getSnapshots().setResimulating(lua::Stack::read<bool>(L, 1));
    return 0;
}

int SnapshotsBinding::resimulating(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getSnapshots().isResimulating());
    return 1;
}

int SnapshotsBinding::setSimulating(lua_State* L) {
    lua::Runtime::getEngine(L).getSnapshots().setSimulating(lua::Stack::read<bool>(L, 1));
    return 0;
}

int SnapshotsBinding::simulating(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getSnapshots().isSimulating());
    return 1;
}

int SnapshotsBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"add", &lua::Binding::native<&add>},
        {"addTable", &lua::Binding::native<&addTable>},
        {"save", &lua::Binding::native<&save>},
        {"restore", &lua::Binding::native<&restore>},
        {"discard", &lua::Binding::native<&discard>},
        {"hasStep", &lua::Binding::native<&hasStep>},
        {"hash", &lua::Binding::native<&hash>},
        {"hashes", &lua::Binding::native<&hashes>},
        {"compare", &lua::Binding::native<&compare>},
        {"setResimulating", &lua::Binding::native<&setResimulating>},
        {"resimulating", &lua::Binding::native<&resimulating>},
        {"setSimulating", &lua::Binding::native<&setSimulating>},
        {"simulating", &lua::Binding::native<&simulating>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void SnapshotsBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.snapshots", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
