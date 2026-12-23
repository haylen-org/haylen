#pragma once

#include <lua.hpp>

namespace haylen::lua {

// An options table that is being read, with the table that holds it, so a table that holds itself, such as the options of an emitter that are the effect of its own sub-emitter, fails instead of being read forever.
struct OpenTable {
    const void* table = nullptr;
    const OpenTable* outer = nullptr;

    // Whether the value at the index is this table or one that holds it.
    [[nodiscard]] bool holds(lua_State* L, int index) const noexcept {
        const void* value = lua_topointer(L, index);
        for (const OpenTable* open = this; open != nullptr; open = open->outer) {
            if (open->table == value) {
                return true;
            }
        }

        return false;
    }
};

} // namespace haylen::lua
