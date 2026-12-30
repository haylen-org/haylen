#pragma once

#include <lua.hpp>

#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/lua/ValueError.hpp"

namespace haylen::lua {

// Checks the values that the converters read. A value at a positive index is an argument of the running function, whose problem is the argument error of Lua with a short reason. A value at a negative index is one that native code pushed, such as a field of a table, so its problem is a `ValueError`, which whoever reads the table completes with the name of the field.
class ValueCheck final {
  public:
    // Raise the problem, and so never return: the reason as it is, a value of another type than the expected one, and a name that is none of the names, which the error of a value that is no argument lists.
    static int fail(lua_State* L, int index, std::string_view reason);
    static int failType(lua_State* L, int index, std::string_view expected);
    static int failName(lua_State* L, int index, std::string_view name, std::span<const std::string_view> names);

    static void require(lua_State* L, int index, bool condition, std::string_view reason) {
        if (!condition) {
            fail(L, index, reason);
        }
    }

    static void requireType(lua_State* L, int index, int type);
    [[nodiscard]] static lua_Integer readInteger(lua_State* L, int index);
    [[nodiscard]] static lua_Number readNumber(lua_State* L, int index);

    // Read a number and refuse one that the type it converts to does not hold: an integer outside of the ends, whose lower one is 0 for an unsigned type, and a finite number farther from 0 than the largest one.
    [[nodiscard]] static lua_Integer readInteger(lua_State* L, int index, lua_Integer lowest, lua_Integer highest);
    [[nodiscard]] static lua_Number readNumber(lua_State* L, int index, lua_Number largest);
    [[nodiscard]] static std::string_view readText(lua_State* L, int index);

    // Run `read`, and hand on the error of a value that it cannot read with the field, or the item counted from 1, around that value in its path.
    template <typename Read> static decltype(auto) inField(std::string_view field, Read&& read) {
        try {
            return read();
        } catch (const ValueError& error) {
            throw error.inField(field);
        }
    }

    template <typename Read> static decltype(auto) inItem(std::size_t item, Read&& read) {
        try {
            return read();
        } catch (const ValueError& error) {
            throw error.inItem(item);
        }
    }

    // Runs `read`, and hands on the error of a value that the function returned with its name.
    template <typename Read> static decltype(auto) inFunction(std::string_view function, Read&& read) {
        try {
            return read();
        } catch (const ValueError& error) {
            throw error.inFunction(function);
        }
    }

  private:
    // An enum with more names than this, such as the keys of a keyboard, is one whose reference page lists them.
    static constexpr std::size_t kMaxListedNames = 32;
};

} // namespace haylen::lua
