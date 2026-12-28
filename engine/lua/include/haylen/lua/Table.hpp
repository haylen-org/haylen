#pragma once

#include <lua.hpp>

#include <concepts>
#include <exception>
#include <initializer_list>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/ValueError.hpp"

namespace haylen::lua {

class Options;

// Reads option tables, whose fields are optional and whose unknown keys are errors.
class Table final {
  public:
    using FieldNames = std::span<const std::string_view>;

    // Raises a Lua error for the first key of the table at index that none of the lists name, so a misspelled option never goes unnoticed.
    static void checkFields(lua_State* L, int index, std::span<const FieldNames> allowed);

    static void checkFields(lua_State* L, int index, std::initializer_list<FieldNames> allowed) {
        checkFields(L, index, std::span<const FieldNames>(allowed.begin(), allowed.size()));
    }

    // Raises the error of the option named `field` when the value on top of the stack is not of the Lua type, and leaves the value there.
    static void requireType(lua_State* L, std::string_view field, int type);

    // Raises the error of the item at the place `item` of the list named `field`, an option or an argument, when the value on top of the stack is not of the Lua type, and leaves the value there.
    static void requireItemType(lua_State* L, std::string_view field, lua_Integer item, int type);

    // Reads the option table at index in one pass over the keys it holds, which suits options read for every draw: `read` receives each key that `own` names with its value on top of the stack, the keys that `extras` name belong to another reader of the same table, and any other key raises the unknown option error.
    template <typename Read> static void readFields(lua_State* L, int index, FieldNames own, std::initializer_list<FieldNames> extras, Read&& read) {
        const int table = lua_absindex(L, index);
        lua_pushnil(L);
        while (lua_next(L, table) != 0) {
            if (const std::optional<std::string_view> key = findKey(L, own, extras)) {
                read(*key);
            }

            lua_pop(L, 1);
        }
    }

    // Reads the value on top of the stack into `target` as the option named `field`, and leaves it there.
    // A value that is not a plain number or boolean is read in a protected call, so whatever its converter raises names the option.
    template <typename T> static void readValue(lua_State* L, std::string_view field, T& target) {
        if constexpr (std::floating_point<T>) {
            if (lua_type(L, -1) == LUA_TNUMBER && Converter<T>::fits(lua_tonumber(L, -1))) {
                target = static_cast<T>(lua_tonumber(L, -1));
                return;
            }
        } else if constexpr (std::same_as<T, bool>) {
            if (lua_isboolean(L, -1)) {
                target = lua_toboolean(L, -1) != 0;
                return;
            }
        }

        lua_pushcfunction(L, &Binding::native<&readProtected<T>>);
        lua_pushvalue(L, -2);
        lua_pushlightuserdata(L, &target);
        if (lua_pcall(L, 2, 0, 0) != LUA_OK) {
            raiseFieldError(L, field);
        }
    }

    // Raises the error at the top of the stack again as a problem with the option named `field` of the running function, such as a value that a binding checks itself.
    static int raiseFieldError(lua_State* L, std::string_view field);

  private:
    friend class Options;

    // Reads an optional field of the table at index into `target`, leaving `target` untouched when the field is absent. Bindings read fields through `Options`, which checks the names of the table first.
    template <typename T> static void readField(lua_State* L, int index, const char* field, T& target) {
        lua_getfield(L, index, field);
        if (!lua_isnil(L, -1)) {
            readValue(L, field, target);
        }

        lua_pop(L, 1);
    }

    // Reads the value at index 1 as a value that is no argument, so its problem keeps its whole reason, which the option around it completes.
    template <typename T> static int readProtected(lua_State* L) {
        T& target = *static_cast<T*>(lua_touserdata(L, 2));
        lua_settop(L, 1);
        try {
            if constexpr (requires(lua_State* state, T& value) { Converter<T>::readInto(state, -1, value); }) {
                Converter<T>::readInto(L, -1, target);
            } else {
                target = Converter<T>::read(L, -1);
            }
        } catch (const ValueError& error) {
            throw std::runtime_error(error.getReason());
        }

        return 0;
    }

    // Returns the key under the value on top of the stack when `own` names it, nothing when `extras` names it, and raises an error for any other key.
    static std::optional<std::string_view> findKey(lua_State* L, FieldNames own, std::initializer_list<FieldNames> extras);

    // Raises the error of an option that none of the lists name, which ends with the closest name that they have.
    [[noreturn]] static void refuseKey(std::string_view key, FieldNames own, std::span<const FieldNames> extras);

    // Raises the error at the top of the stack again as a problem with what `subject` names, such as `The option "size"`, in the running function.
    static int raiseError(lua_State* L, const std::string& subject);
};

} // namespace haylen::lua
