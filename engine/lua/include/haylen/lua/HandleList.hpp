#pragma once

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// An ordered list of native handles that a bulk call of the engine reads in place, such as the bodies whose transforms a 3D physics world hands over in every frame, so the call walks no Lua table. The object that makes a list checks every value that joins it with `Check`, a function that receives the state, the stack index of the owner and the stack index of the value and returns its handle or raises an error, so the list holds only handles of its owner. The list keeps the Lua value of each handle beside it, so `list[index]` returns the value that joined. A `Type` specialization names each kind of list.
// In Lua a list reads like an array: `list[index]` and `#list`, `list[#list + 1] = value` or `list:add(value)` to append, `list[index] = value` to replace, `list:remove(index)` to take one out, the last one without an index, and `list:clear()`.
template <typename Handle, auto Check> class HandleList final {
  public:
    // Pushes a new list of the owner at `owner`, filled from the Lua array at `values` unless that is `nil` or absent.
    static void push(lua_State* L, int owner, int values) {
        const int ownerIndex = lua_absindex(L, owner);
        const int valuesIndex = lua_absindex(L, values);
        const bool filled = !lua_isnoneornil(L, valuesIndex);
        if (filled) {
            luaL_checktype(L, valuesIndex, LUA_TTABLE);
        }

        HandleList& list = Userdata::emplace<HandleList>(L);
        const int listIndex = lua_gettop(L);
        lua_createtable(L, 0, 1);
        lua_pushvalue(L, ownerIndex);
        lua_setfield(L, -2, "owner");
        lua_setiuservalue(L, listIndex, 1);
        if (!filled) {
            return;
        }

        const auto count = static_cast<lua_Integer>(lua_rawlen(L, valuesIndex));
        list.handles.reserve(static_cast<std::size_t>(count));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, valuesIndex, item);
            list.append(L, listIndex, ownerIndex, lua_gettop(L));
            lua_pop(L, 1);
        }
    }

    // The handles of the list at `index`, which raises the error `foreign` unless the owner at `owner` made the list.
    [[nodiscard]] static std::span<const Handle> read(lua_State* L, int index, int owner, const char* foreign) {
        const HandleList& list = Userdata::check<HandleList>(L, index);
        const int ownerIndex = lua_absindex(L, owner);
        Userdata::pushField(L, index, "owner");
        const bool own = lua_rawequal(L, -1, ownerIndex) != 0;
        lua_pop(L, 1);
        if (!own) {
            throw std::runtime_error(foreign);
        }

        return list.handles;
    }

    static void install(lua_State* L) {
        ClassBuilder<HandleList>(L).function("add", &Binding::native<&add>).function("remove", &Binding::native<&remove>).function("clear", &Binding::native<&clear>).meta("__len", &Binding::native<&length>).indexer(&Binding::native<&at>, &Binding::native<&assign>).install();
    }

  private:
    // Checks the value at `value` against the owner and puts it after the last handle, in the list and in the values at the array part of the first user value.
    void append(lua_State* L, int list, int owner, int value) {
        handles.push_back(Check(L, owner, value));
        lua_getiuservalue(L, list, 1);
        lua_pushvalue(L, value);
        lua_rawseti(L, -2, static_cast<lua_Integer>(handles.size()));
        lua_pop(L, 1);
    }

    // Appends with `add(value)`.
    static int add(lua_State* L) {
        HandleList& list = Userdata::check<HandleList>(L, 1);
        luaL_checkany(L, 2);
        Userdata::pushField(L, 1, "owner");
        list.append(L, 1, lua_gettop(L), 2);
        return 0;
    }

    // Takes out the handle at `remove(index)`, or the last one, moves the later ones down by one and returns its value.
    static int remove(lua_State* L) {
        HandleList& list = Userdata::check<HandleList>(L, 1);
        const auto count = static_cast<lua_Integer>(list.handles.size());
        if (count == 0) {
            throw std::runtime_error("The list is empty, so it has nothing to remove.");
        }

        const lua_Integer position = luaL_optinteger(L, 2, count);
        if (position < 1 || position > count) {
            throw std::runtime_error(std::format("The list holds {} values, so it has no position {} to remove.", count, position));
        }

        list.handles.erase(list.handles.begin() + static_cast<std::ptrdiff_t>(position - 1));
        lua_getiuservalue(L, 1, 1);
        const int values = lua_gettop(L);
        lua_rawgeti(L, values, position);
        for (lua_Integer item = position; item < count; ++item) {
            lua_rawgeti(L, values, item + 1);
            lua_rawseti(L, values, item);
        }

        lua_pushnil(L);
        lua_rawseti(L, values, count);
        return 1;
    }

    static int clear(lua_State* L) {
        HandleList& list = Userdata::check<HandleList>(L, 1);
        lua_getiuservalue(L, 1, 1);
        for (std::size_t item = list.handles.size(); item > 0; --item) {
            lua_pushnil(L);
            lua_rawseti(L, -2, static_cast<lua_Integer>(item));
        }

        list.handles.clear();
        return 0;
    }

    // Reads `list[index]`, which is `nil` past the ends, as an array of Lua is, so `ipairs` walks a list.
    static int at(lua_State* L) {
        const HandleList& list = Userdata::check<HandleList>(L, 1);
        const lua_Integer position = luaL_checkinteger(L, 2);
        if (position < 1 || position > static_cast<lua_Integer>(list.handles.size())) {
            lua_pushnil(L);
            return 1;
        }

        lua_getiuservalue(L, 1, 1);
        lua_rawgeti(L, -1, position);
        return 1;
    }

    // Replaces the value at `list[index] = value`, or appends it one past the last.
    static int assign(lua_State* L) {
        HandleList& list = Userdata::check<HandleList>(L, 1);
        const auto count = static_cast<lua_Integer>(list.handles.size());
        const lua_Integer position = luaL_checkinteger(L, 2);
        if (position < 1 || position > count + 1) {
            throw std::runtime_error(std::format("The list holds {} values, so a value goes at a position from 1 to {}.", count, count + 1));
        }

        if (lua_isnil(L, 3)) {
            throw std::runtime_error("A list holds no nil. Take a value out with \"remove\".");
        }

        Userdata::pushField(L, 1, "owner");
        const int owner = lua_gettop(L);
        if (position == count + 1) {
            list.append(L, 1, owner, 3);
            return 0;
        }

        list.handles[static_cast<std::size_t>(position - 1)] = Check(L, owner, 3);
        lua_getiuservalue(L, 1, 1);
        lua_pushvalue(L, 3);
        lua_rawseti(L, -2, position);
        return 0;
    }

    static int length(lua_State* L) {
        lua_pushinteger(L, static_cast<lua_Integer>(Userdata::check<HandleList>(L, 1).handles.size()));
        return 1;
    }

    std::vector<Handle> handles;
};

} // namespace haylen::lua
