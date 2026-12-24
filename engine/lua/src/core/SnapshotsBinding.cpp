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
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "modules/SnapshotsModule.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::core {

// A part without an owner of its own belongs to the snapshots that a script made, whose place is the one before the arguments, and otherwise to the scripts of the app.
int SnapshotsBinding::addPart(lua_State* L, haylen::core::Snapshots& snapshots, int first, std::unique_ptr<haylen::core::SnapshotPartProvider> part) {
    const auto name = lua::Stack::read<std::string>(L, first);
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, first + 2, first - 1);
    SnapshotParts& parts = lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<lua::modules::SnapshotsModule>().getParts();
    const std::shared_ptr<haylen::core::Connection::Link> link = parts.add(snapshots, name, std::move(part), listener.lifetime);
    lua::Owners::pushConnection(L, listener, haylen::core::Connection(link));
    return 1;
}

// Runs a function on the snapshots of the app, which the functions of the module reach.
template <SnapshotsBinding::Function Run> int SnapshotsBinding::ofApp(lua_State* L) {
    return Run(L, lua::Runtime::getEngine(L).getSnapshots(), 1);
}

// Runs a function on the snapshots that the script made, whose methods take them first.
template <SnapshotsBinding::Function Run> int SnapshotsBinding::ofObject(lua_State* L) {
    return Run(L, lua::Userdata::check<haylen::core::Snapshots>(L, 1), 2);
}

// Adds a part with `snapshots.add(name, part, {owner})`, where the part is a table with the methods `save(step)`, which returns the hash of the state as an integer, `restore(step)` and, optionally, `discard(before)`, or an object whose type keeps its own states, such as a timer scheduler.
int SnapshotsBinding::add(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    const auto name = lua::Stack::read<std::string>(L, first);
    if (lua_type(L, first + 1) == LUA_TUSERDATA) {
        std::unique_ptr<haylen::core::SnapshotPartProvider> part = lua::SnapshotSubjects::find(L, first + 1, name);
        luaL_argexpected(L, part != nullptr, first + 1, "a table of methods or an object that keeps its own states");
        return addPart(L, snapshots, first, std::move(part));
    }

    luaL_checktype(L, first + 1, LUA_TTABLE);
    return addPart(L, snapshots, first, std::make_unique<ScriptedSnapshotPart>(L, first + 1, name));
}

// Marks a plain table as the state of the game with `snapshots.addTable(name, state, {owner})`.
int SnapshotsBinding::addTable(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    const auto name = lua::Stack::read<std::string>(L, first);
    luaL_checktype(L, first + 1, LUA_TTABLE);
    return addPart(L, snapshots, first, std::make_unique<ScriptedTablePart>(L, first + 1, name));
}

int SnapshotsBinding::save(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    const std::uint64_t hash = snapshots.save(lua::Stack::read<std::uint64_t>(L, first));
    lua_pushinteger(L, static_cast<lua_Integer>(hash));
    return 1;
}

int SnapshotsBinding::restore(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    snapshots.restore(lua::Stack::read<std::uint64_t>(L, first));
    return 0;
}

int SnapshotsBinding::discard(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    snapshots.discard(lua::Stack::read<std::uint64_t>(L, first));
    return 0;
}

int SnapshotsBinding::hasStep(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    lua::Stack::push(L, snapshots.hasStep(lua::Stack::read<std::uint64_t>(L, first)));
    return 1;
}

int SnapshotsBinding::hash(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    const std::uint64_t value = snapshots.getHash(lua::Stack::read<std::uint64_t>(L, first));
    lua_pushinteger(L, static_cast<lua_Integer>(value));
    return 1;
}

// Returns the hash of every part in a step with `snapshots.hashes(step)`, a list of `{name, hash}` in the order of the names.
int SnapshotsBinding::hashes(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    const std::span<const haylen::core::Snapshots::PartHash> parts = snapshots.getHashes(lua::Stack::read<std::uint64_t>(L, first));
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
int SnapshotsBinding::compare(lua_State* L, haylen::core::Snapshots& snapshots, int first) {
    const auto step = lua::Stack::read<std::uint64_t>(L, first);
    luaL_checktype(L, first + 1, LUA_TTABLE);
    std::vector<haylen::core::Snapshots::PartHash> remote;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, first + 1));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, first + 1, place);
        luaL_argexpected(L, lua_istable(L, -1), first + 1, "a list of tables with a name and a hash");
        lua_getfield(L, -1, "name");
        lua_getfield(L, -2, "hash");
        luaL_argexpected(L, lua_type(L, -2) == LUA_TSTRING && lua_isinteger(L, -1), first + 1, "a list of tables with a name and a hash");
        remote.push_back({.name = lua::Stack::read<std::string>(L, -2), .hash = static_cast<std::uint64_t>(lua_tointeger(L, -1))});
        lua_pop(L, 3);
    }

    const std::optional<haylen::core::Snapshots::Desync> desync = snapshots.compare(step, remote);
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

// Makes the snapshots of one more simulation in the app with `snapshots.newSnapshots({owner})`, such as those of each player of a match that plays inside it.
int SnapshotsBinding::newSnapshots(lua_State* L) {
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 1);
    auto snapshots = std::make_shared<haylen::core::Snapshots>(lua::Runtime::getEngine(L).getEvents());
    if (listener.owner != 0) {
        lua::Owners::add(L, listener.owner, std::make_shared<Ending>(snapshots));
    }

    lua::Userdata::emplace<haylen::core::Snapshots>(L, std::move(snapshots));
    return 1;
}

int SnapshotsBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"add", &lua::Binding::native<&ofApp<&add>>},
        {"addTable", &lua::Binding::native<&ofApp<&addTable>>},
        {"save", &lua::Binding::native<&ofApp<&save>>},
        {"restore", &lua::Binding::native<&ofApp<&restore>>},
        {"discard", &lua::Binding::native<&ofApp<&discard>>},
        {"hasStep", &lua::Binding::native<&ofApp<&hasStep>>},
        {"hash", &lua::Binding::native<&ofApp<&hash>>},
        {"hashes", &lua::Binding::native<&ofApp<&hashes>>},
        {"compare", &lua::Binding::native<&ofApp<&compare>>},
        {"newSnapshots", &lua::Binding::native<&newSnapshots>},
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
    lua::ClassBuilder<haylen::core::Snapshots>(L).function("add", &lua::Binding::native<&ofObject<&add>>).function("addTable", &lua::Binding::native<&ofObject<&addTable>>).function("save", &lua::Binding::native<&ofObject<&save>>).function("restore", &lua::Binding::native<&ofObject<&restore>>).function("discard", &lua::Binding::native<&ofObject<&discard>>).function("hasStep", &lua::Binding::native<&ofObject<&hasStep>>).function("hash", &lua::Binding::native<&ofObject<&hash>>).function("hashes", &lua::Binding::native<&ofObject<&hashes>>).function("compare", &lua::Binding::native<&ofObject<&compare>>).install();
    lua::Binding::preload(L, "haylen.snapshots", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
