#pragma once

#include <lua.hpp>

#include <format>
#include <stdexcept>

#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// Adds methods to a type that another module bound with `ClassBuilder`, for a module that builds on it, such as the 3D graphics, which cast rays at the nodes of a 3D tree. The module that bound the type installs first, and nothing happens in an app that leaves that module out, whose scripts hold no object of the type.
template <Bound T> class ClassExtension final {
  public:
    explicit ClassExtension(lua_State* L) : state(L), top(lua_gettop(L)) {
        if (luaL_getmetatable(L, Type<T>::kName) != LUA_TNIL) {
            lua_getfield(L, -1, "__index");
            lua_getupvalue(L, -1, 1);
            methods = lua_gettop(L);
        }
    }

    ~ClassExtension() {
        lua_settop(state, top);
    }

    ClassExtension(const ClassExtension&) = delete;
    ClassExtension& operator=(const ClassExtension&) = delete;

    // Throws `std::logic_error` for a name that a method of the type already has, which two modules would otherwise take from each other.
    ClassExtension& function(const char* name, lua_CFunction callable) {
        if (methods == 0) {
            return *this;
        }

        if (lua_getfield(state, methods, name) != LUA_TNIL) {
            throw std::logic_error(std::format("The type \"{}\" already has a method \"{}\". Give the method that you add another name.", Type<T>::kName, name));
        }

        lua_pop(state, 1);
        lua_pushcfunction(state, callable);
        lua_setfield(state, methods, name);
        return *this;
    }

  private:
    lua_State* state;
    int top = 0;
    int methods = 0;
};

} // namespace haylen::lua
