#pragma once

#include <lua.hpp>

#include <cmath>
#include <concepts>
#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua {

// Converts values between C++ and the Lua stack. Specializations exist for scalars, strings, enums with names, math types and bound userdata.
template <typename T> struct Converter;

template <ValueBound T> struct Converter<T> {
    static void push(lua_State* L, T value) {
        Userdata::emplace<T>(L, std::move(value));
    }
    static T read(lua_State* L, int index) {
        return Userdata::check<T>(L, index);
    }
    static bool is(lua_State* L, int index) {
        return Userdata::test<T>(L, index) != nullptr;
    }
};

template <SharedBound T> struct Converter<std::shared_ptr<T>> {
    static void push(lua_State* L, std::shared_ptr<T> value) {
        if (!value) {
            lua_pushnil(L);
            return;
        }

        Userdata::emplace<T>(L, std::move(value));
    }
    static std::shared_ptr<T> read(lua_State* L, int index) {
        return Userdata::checkShared<T>(L, index);
    }
    static bool is(lua_State* L, int index) {
        return Userdata::test<T>(L, index) != nullptr;
    }
};

template <> struct Converter<bool> {
    static void push(lua_State* L, bool value) {
        lua_pushboolean(L, value ? 1 : 0);
    }
    static bool read(lua_State* L, int index) {
        ValueCheck::requireType(L, index, LUA_TBOOLEAN);
        return lua_toboolean(L, index) != 0;
    }
    static bool is(lua_State* L, int index) {
        return lua_isboolean(L, index);
    }
};

template <typename T>
concept Integer = std::integral<T> && !std::same_as<T, bool>;

template <Integer T> struct Converter<T> {
    static void push(lua_State* L, T value) {
        lua_pushinteger(L, static_cast<lua_Integer>(value));
    }
    static T read(lua_State* L, int index) {
        // Narrow integers never wrap silently, so a light mask of 300 is an error instead of 44.
        constexpr lua_Integer lowest = std::is_unsigned_v<T> ? 0 : static_cast<lua_Integer>(std::numeric_limits<T>::min());
        constexpr lua_Integer highest = std::in_range<lua_Integer>(std::numeric_limits<T>::max()) ? static_cast<lua_Integer>(std::numeric_limits<T>::max()) : std::numeric_limits<lua_Integer>::max();
        return static_cast<T>(ValueCheck::readInteger(L, index, lowest, highest));
    }
    static bool is(lua_State* L, int index) {
        return lua_isinteger(L, index) != 0;
    }
};

// A number reaches Lua without a negative zero, which adding zero turns positive, so the coordinates of a rectangle at the origin never print as `-0`. A finite number of Lua past the range of the type is an error, since converting it is undefined, while infinities and NaN convert as they are.
template <std::floating_point T> struct Converter<T> {
    static void push(lua_State* L, T value) {
        lua_pushnumber(L, static_cast<lua_Number>(value) + 0.0);
    }
    static T read(lua_State* L, int index) {
        return static_cast<T>(ValueCheck::readNumber(L, index, static_cast<lua_Number>(std::numeric_limits<T>::max())));
    }
    static bool is(lua_State* L, int index) {
        return lua_type(L, index) == LUA_TNUMBER;
    }

    // Reads an optional argument, which is the fallback when it is absent or nil.
    static T readOr(lua_State* L, int index, lua_Number fallback) {
        const lua_Number value = luaL_optnumber(L, index, fallback);
        ValueCheck::require(L, index, fits(value), "number out of range");
        return static_cast<T>(value);
    }

    // Reads a component of a value that a call makes from its numbers, such as the `y` of a vector, which is the fallback only when the call ends before it. A nil in its place is an error, since it comes from a wrong name, such as a missing field of a table.
    static T readComponent(lua_State* L, int index, lua_Number fallback) {
        return lua_type(L, index) == LUA_TNONE ? static_cast<T>(fallback) : read(L, index);
    }

    // Converts a number that is no argument, such as a field of a table. Only a float holds fewer numbers than Lua, so the error names the range of a float.
    static T fromNumber(lua_Number value) {
        if (!fits(value)) {
            throw std::runtime_error(std::format("The number {} lies outside the numbers from -3.4028234663853e+38 to 3.4028234663853e+38 that the engine holds.", value));
        }

        return static_cast<T>(value);
    }

    [[nodiscard]] static bool fits(lua_Number value) noexcept {
        return !std::isfinite(value) || std::fabs(value) <= static_cast<lua_Number>(std::numeric_limits<T>::max());
    }
};

template <> struct Converter<std::string> {
    static void push(lua_State* L, const std::string& value) {
        lua_pushlstring(L, value.data(), value.size());
    }
    static std::string read(lua_State* L, int index) {
        return std::string(ValueCheck::readText(L, index));
    }
    static bool is(lua_State* L, int index) {
        return lua_type(L, index) == LUA_TSTRING;
    }
};

template <> struct Converter<std::string_view> {
    static void push(lua_State* L, std::string_view value) {
        lua_pushlstring(L, value.data(), value.size());
    }
    static std::string_view read(lua_State* L, int index) {
        return ValueCheck::readText(L, index);
    }
    static bool is(lua_State* L, int index) {
        return lua_type(L, index) == LUA_TSTRING;
    }
};

template <> struct Converter<const char*> {
    static void push(lua_State* L, const char* value) {
        lua_pushstring(L, value);
    }
};

template <typename T> struct Converter<std::optional<T>> {
    static void push(lua_State* L, const std::optional<T>& value) {
        if (value) {
            Converter<T>::push(L, *value);
            return;
        }

        lua_pushnil(L);
    }
    static std::optional<T> read(lua_State* L, int index) {
        if (lua_isnoneornil(L, index)) {
            return std::nullopt;
        }

        return Converter<T>::read(L, index);
    }
    static bool is(lua_State* L, int index) {
        return lua_isnoneornil(L, index) || Converter<T>::is(L, index);
    }
};

template <typename T> struct Converter<std::vector<T>> {
    static void push(lua_State* L, const std::vector<T>& values) {
        lua_createtable(L, static_cast<int>(values.size()), 0);
        for (std::size_t index = 0; index < values.size(); ++index) {
            Converter<T>::push(L, values[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }
    }
    static std::vector<T> read(lua_State* L, int index) {
        std::vector<T> values;
        readInto(L, index, values);
        return values;
    }

    // Reads the list into `values`, keeping its storage, so a list read every frame allocates nothing once it has grown. The elements are read raw, so the length is the raw one too, which no `__len` of the table can make up.
    static void readInto(lua_State* L, int index, std::vector<T>& values) {
        ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto length = static_cast<std::size_t>(lua_rawlen(L, table));
        values.clear();
        values.reserve(length);
        for (std::size_t element = 1; element <= length; ++element) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(element));
            ValueCheck::inItem(element, [&] { values.push_back(Converter<T>::read(L, -1)); });
            lua_pop(L, 1);
        }
    }
    static bool is(lua_State* L, int index) {
        return lua_istable(L, index);
    }
};

template <haylen::core::NamedEnum T> struct Converter<T> {
    static void push(lua_State* L, T value) {
        Converter<std::string_view>::push(L, haylen::core::EnumNames<T>::name(value));
    }
    static T read(lua_State* L, int index) {
        const std::string_view name = Converter<std::string_view>::read(L, index);
        const std::optional<T> value = haylen::core::EnumNames<T>::fromName(name);
        if (!value) {
            ValueCheck::failName(L, index, name, listNames());
        }

        return *value;
    }
    static bool is(lua_State* L, int index) {
        return lua_type(L, index) == LUA_TSTRING && haylen::core::EnumNames<T>::fromName(Converter<std::string_view>::read(L, index)).has_value();
    }

  private:
    [[nodiscard]] static std::vector<std::string_view> listNames() {
        std::vector<std::string_view> names;
        for (const auto& [name, value] : haylen::core::EnumNames<T>::kNames) {
            names.push_back(name);
        }

        return names;
    }
};

} // namespace haylen::lua
