#pragma once

#include <lua.hpp>

#include <cstddef>
#include <stdexcept>
#include <vector>

#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::net {

// The tables of a script that hold the fields of the objects of one state replicator. They live in the user value of the replicator, so a table that refers back to it never keeps it alive, and the subjects reach them through the Lua state of the call that runs, so an error of a table reaches whoever made that call.
class StateTables final {
  public:
    // Opens the tables for as long as one call of the replicator at the index runs.
    class Scope final {
      public:
        Scope(StateTables& opened, lua_State* L, int index) : tables(opened) {
            if (tables.state != nullptr) {
                throw std::logic_error("The state replicator is still showing or capturing the state. Call it again once that call returned.");
            }

            lua::Userdata::pushField(L, index, kField);
            if (lua_isnil(L, -1)) {
                lua_newtable(L);
                lua::Userdata::setField(L, index, kField, -1);
            }

            const int slot = lua_absindex(L, -1);
            for (const lua_Integer key : tables.released) {
                lua_pushnil(L);
                lua_rawseti(L, slot, key);
            }

            tables.released.clear();
            tables.state = L;
            tables.position = slot;
        }
        ~Scope() {
            tables.state = nullptr;
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
        Scope(Scope&&) = delete;
        Scope& operator=(Scope&&) = delete;

      private:
        static constexpr const char* kField = "tables";

        StateTables& tables;
    };

    // Keeps the table at the index and returns its key.
    [[nodiscard]] lua_Integer add(int index) {
        // Room for every key keeps the release free of allocations.
        released.reserve(released.size() + ++count);
        lua_pushvalue(state, index);
        lua_rawseti(state, position, ++last);
        return last;
    }

    // Lets the table go, which leaves with the next call, since an object may end outside of any.
    void release(lua_Integer key) noexcept {
        --count;
        released.push_back(key);
    }

    // Pushes the table and returns the Lua state that holds it.
    [[nodiscard]] lua_State* push(lua_Integer key) const {
        luaL_checkstack(state, 4, "The state replicator needs more room.");
        lua_rawgeti(state, position, key);
        return state;
    }

  private:
    lua_State* state = nullptr;
    int position = 0;
    lua_Integer last = 0;
    std::size_t count = 0;
    std::vector<lua_Integer> released;
};

} // namespace haylen::lua::net
