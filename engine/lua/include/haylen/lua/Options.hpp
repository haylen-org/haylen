#pragma once

#include <lua.hpp>

#include <initializer_list>
#include <optional>
#include <span>

#include "haylen/lua/Table.hpp"

namespace haylen::lua {

// Reads the options table at an index: it raises `Unknown option "<key>".` for a key that none of the lists of accepted names holds, and reads each field that a binding asks for into its target.
class Options final {
  public:
    // Raises the error of a value that is no table, as `ValueCheck` raises it: the argument error of a positive index and the error of a value of the running function for a negative one. An argument that a caller may leave out goes through `find`.
    Options(lua_State* L, int index, std::span<const Table::FieldNames> accepted);
    Options(lua_State* L, int index, std::initializer_list<Table::FieldNames> accepted) : Options(L, index, std::span<const Table::FieldNames>(accepted.begin(), accepted.size())) {}

    // Returns no reader when the argument at the index is none or nil, and raises when it is no table.
    [[nodiscard]] static std::optional<Options> find(lua_State* L, int index, std::span<const Table::FieldNames> accepted);
    [[nodiscard]] static std::optional<Options> find(lua_State* L, int index, std::initializer_list<Table::FieldNames> accepted) {
        return find(L, index, std::span<const Table::FieldNames>(accepted.begin(), accepted.size()));
    }

    // Returns a reader that checks no names, for a table whose names another reader of the same table checks or that holds more than options, such as a table that the engine returned or an object of the app.
    [[nodiscard]] static Options unchecked(lua_State* L, int index);

    // Reads the field into `target`, and leaves `target` untouched when the table lacks it.
    template <typename T> void read(const char* field, T& target) const {
        Table::readField(state, table, field, target);
    }

    // Pushes the field and returns `true`, or pushes nothing and returns `false` when the table lacks it, for a value that the caller keeps on the stack, such as an owner.
    [[nodiscard]] bool push(const char* field) const;

  private:
    Options(lua_State* L, int index);

    lua_State* state;
    int table;
};

} // namespace haylen::lua
