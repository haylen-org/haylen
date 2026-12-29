#include "runtime/ModuleLoader.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/MissingMember.hpp"
#include "haylen/lua/Runtime.hpp"

namespace haylen::lua {

ModuleLoader::Loading::Loading(lua_State* L, const char* name) : state(L), module(name) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &kInnermost);
    outer = static_cast<Loading*>(lua_touserdata(L, -1));
    lua_pop(L, 1);

    for (const Loading* loading = outer; loading != nullptr; loading = loading->outer) {
        if (std::string_view(loading->module) == name) {
            throw std::runtime_error(describeCycle(*loading));
        }
    }

    lua_pushlightuserdata(L, this);
    lua_rawsetp(L, LUA_REGISTRYINDEX, &kInnermost);
}

// The entry stays in the registry, so the end of a load never allocates.
ModuleLoader::Loading::~Loading() {
    lua_pushlightuserdata(state, outer);
    lua_rawsetp(state, LUA_REGISTRYINDEX, &kInnermost);
}

std::string ModuleLoader::Loading::describeCycle(const Loading& first) const {
    std::string chain = "\"" + std::string(module) + "\"";
    for (const Loading* loading = outer; loading != &first; loading = loading->outer) {
        chain.insert(0, "\"" + std::string(loading->module) + "\", ");
    }

    chain.insert(0, "\"" + std::string(module) + "\", ");
    return "The module \"" + std::string(module) + "\" is required again while it still loads, through " + chain + ". Move one of these calls of \"require\" into the function that uses the module.";
}

void ModuleLoader::install(lua_State* L, lua_CFunction packageSearcher) {
    lua_pushcfunction(L, &Binding::native<&require>);
    lua_setglobal(L, "require");

    lua_getglobal(L, "package");
    lua_createtable(L, 2, 0);
    lua_pushcfunction(L, &Binding::native<&searchPreloaded>);
    lua_rawseti(L, -2, 1);
    lua_pushcfunction(L, packageSearcher);
    lua_rawseti(L, -2, 2);
    lua_setfield(L, -2, "searchers");
    lua_pop(L, 1);
}

int ModuleLoader::require(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (pushLoaded(L, name)) {
        return 1;
    }

    const Loading loading(L, name);
    findLoader(L, name);
    return run(L, name);
}

bool ModuleLoader::pushLoaded(lua_State* L, const char* name) {
    lua_settop(L, 1);
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
    lua_getfield(L, 2, name);
    if (lua_toboolean(L, -1) != 0) {
        return true;
    }

    lua_pop(L, 1);
    return false;
}

void ModuleLoader::findLoader(lua_State* L, const char* name) {
    lua_getfield(L, 2, "package");
    if (lua_type(L, -1) != LUA_TTABLE || lua_getfield(L, -1, "searchers") != LUA_TTABLE) {
        throw std::runtime_error("The field \"searchers\" of \"package\" must be a table of functions, which find the modules of \"require\".");
    }

    const int searchers = lua_gettop(L);
    std::string reports;
    for (int index = 1;; ++index) {
        if (lua_rawgeti(L, searchers, index) == LUA_TNIL) {
            throw std::runtime_error("The module \"" + std::string(name) + "\" was not found." + reports);
        }

        lua_pushstring(L, name);
        lua_call(L, 1, 2);
        if (lua_isfunction(L, -2) != 0) {
            break;
        }

        if (lua_type(L, -2) == LUA_TSTRING) {
            reports += " ";
            reports += lua_tostring(L, -2);
        }

        lua_pop(L, 2);
    }

    // Only the loader and its data stay, without the package table and the searchers.
    lua_copy(L, -2, 3);
    lua_copy(L, -1, 4);
    lua_settop(L, 4);
}

int ModuleLoader::run(lua_State* L, const char* name) {
    lua_pushvalue(L, 3);
    lua_pushvalue(L, 1);
    lua_pushvalue(L, 4);
    lua_call(L, 2, 1);
    if (!lua_isnil(L, -1)) {
        lua_setfield(L, 2, name);
    } else {
        lua_pop(L, 1);
    }

    // A module that returns nothing and gives `package.loaded` no value counts as loaded with the value true.
    if (lua_getfield(L, 2, name) == LUA_TNIL) {
        lua_pushboolean(L, 1);
        lua_copy(L, -1, -2);
        lua_setfield(L, 2, name);
    }

    guardPlugin(L, name);
    lua_pushvalue(L, 4);
    return 2;
}

void ModuleLoader::guardPlugin(lua_State* L, const std::string& name) {
    if (Runtime::getEngine(L).getConfig().plugins.contains(name)) {
        MissingMember::guardPlugin(L, name);
    }
}

// The modules of the engine, of Varn and of plugins wait in the preload table of the state until a script requires them.
int ModuleLoader::searchPreloaded(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
    if (lua_getfield(L, -1, name) == LUA_TNIL) {
        lua_pushliteral(L, "No module of the engine or of a plugin has this name.");
        return 1;
    }

    lua_pushliteral(L, ":preload:");
    return 2;
}

} // namespace haylen::lua
