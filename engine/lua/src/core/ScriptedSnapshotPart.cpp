#include "core/ScriptedSnapshotPart.hpp"

#include <format>
#include <stdexcept>

#include "haylen/lua/Runtime.hpp"

namespace haylen::lua::core {

ScriptedSnapshotPart::ScriptedSnapshotPart(lua_State* L, int index, std::string_view partName) : name(partName) {
    luaL_checktype(L, index, LUA_TTABLE);
    for (const char* method : {"save", "restore"}) {
        lua_getfield(L, index, method);
        const bool present = lua_isfunction(L, -1);
        lua_pop(L, 1);
        if (!present) {
            throw std::runtime_error(std::format("The part \"{}\" of the snapshots needs the methods \"save\" and \"restore\", and \"discard\" when it keeps states to forget.", name));
        }
    }

    table = lua::Reference(L, index);
}

bool ScriptedSnapshotPart::pushCall(lua_State* L, const char* method, std::uint64_t step) const {
    table.push(L);
    lua_getfield(L, -1, method);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 2);
        return false;
    }

    lua_insert(L, -2);
    lua_pushinteger(L, static_cast<lua_Integer>(step));
    return true;
}

std::uint64_t ScriptedSnapshotPart::save(std::uint64_t step) {
    std::uint64_t hash = 0;
    // clang-format off
    lua::Runtime::protectedRun(table.getState(), [this, step, &hash](lua_State* L) {
        if (!pushCall(L, "save", step)) {
            throw std::invalid_argument(std::format("The part \"{}\" of the snapshots has no method \"save\".", name));
        }

        lua_call(L, 2, 1);
        if (lua_isinteger(L, -1) == 0) {
            throw std::invalid_argument(std::format("The method \"save\" of the part \"{}\" of the snapshots returns the hash of the state of the step as an integer.", name));
        }

        hash = static_cast<std::uint64_t>(lua_tointeger(L, -1));
        lua_pop(L, 1);
    });
    // clang-format on
    return hash;
}

void ScriptedSnapshotPart::restore(std::uint64_t step) {
    // clang-format off
    lua::Runtime::protectedRun(table.getState(), [this, step](lua_State* L) {
        if (!pushCall(L, "restore", step)) {
            throw std::invalid_argument(std::format("The part \"{}\" of the snapshots has no method \"restore\".", name));
        }

        lua_call(L, 2, 0);
    });
    // clang-format on
}

// A failure of `discard` reaches the error screen, since the snapshots forget the steps whatever the part answers.
void ScriptedSnapshotPart::discard(std::uint64_t before) noexcept {
    lua_State* L = table.getState();
    // clang-format off
    lua::Runtime::runReporting(L, [this, L, before] {
        lua::Runtime::protectedRun(L, [this, before](lua_State* running) {
            if (pushCall(running, "discard", before)) {
                lua_call(running, 2, 0);
            }
        });
    });
    // clang-format on
}

} // namespace haylen::lua::core
