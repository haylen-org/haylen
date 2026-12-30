#pragma once

#include <lua.hpp>

#include <format>
#include <stdexcept>

#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// Adds methods to a type that another module bound with `ClassBuilder`, for a module that builds on it, such as the 3D graphics, which cast rays at the nodes of a 3D tree. The module that binds the type installs first, and a module that also runs in an app without the plugin of that type asks `ScriptPlugin::holdsPlugin` before it extends it.
template <Bound T> class ClassExtension final {
  public:
    // Throws `std::logic_error` while no module bound the type.
    explicit ClassExtension(lua_State* L) : state(L), top(lua_gettop(L)) {
        if (luaL_getmetatable(L, Type<T>::kName) == LUA_TNIL) {
            lua_settop(L, top);
            throw std::logic_error(std::format("The type \"{}\" is not bound yet. Add the module that binds it before the module that adds methods to it.", Type<T>::kName));
        }

        // The function under `__index` holds the methods and then the getters of the properties.
        lua_getfield(L, -1, "__index");
        const int index = lua_gettop(L);
        lua_getupvalue(L, index, 1);
        methods = lua_gettop(L);
        lua_getupvalue(L, index, 2);
        getters = lua_gettop(L);
    }

    ~ClassExtension() {
        lua_settop(state, top);
    }

    ClassExtension(const ClassExtension&) = delete;
    ClassExtension& operator=(const ClassExtension&) = delete;

    // Throws `std::logic_error` for a name that a method or a property of the type already has, which two modules would otherwise take from each other.
    ClassExtension& function(const char* name, lua_CFunction callable) {
        if (lua_getfield(state, methods, name) != LUA_TNIL || lua_getfield(state, getters, name) != LUA_TNIL) {
            throw std::logic_error(std::format("The type \"{}\" already has a member \"{}\". Give the method that you add another name.", Type<T>::kName, name));
        }

        lua_pop(state, 2);
        lua_pushcfunction(state, callable);
        lua_setfield(state, methods, name);
        return *this;
    }

  private:
    lua_State* state;
    int top = 0;
    int methods = 0;
    int getters = 0;
};

} // namespace haylen::lua
