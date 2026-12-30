#include "haylen/lua/Binding.hpp"

#include <exception>
#include <stdexcept>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/MissingMember.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "toolkit/ModuleReplacement.hpp"
#include "varn/runtime/Runtime.h"

namespace haylen::lua {

void Binding::pushFailure(lua_State* L, const std::exception& failure) {
    if (const auto* coded = dynamic_cast<const CodedError*>(&failure)) {
        CodedError::push(L, coded->getCode(), coded->what(), coded->getData());
        return;
    }

    const std::string message = haylen::core::ExceptionText::describe(failure);
    luaL_where(L, 1);
    lua_pushlstring(L, message.data(), message.size());
    lua_concat(L, 2);
}

void Binding::preload(lua_State* L, const char* name, lua_CFunction opener) {
    if (!Runtime::getEngine(L).getService<ScriptPlugin>().getRuntime().addModule(name, opener)) {
        throw std::runtime_error("The Lua module \"" + std::string(name) + "\" cannot be added, because a built-in module, such as \"json\", or another module of the engine already has its name. Give the module another name.");
    }

    lua_getglobal(L, "package");
    lua_getfield(L, -1, "preload");
    pushOpener(L, name, opener);
    lua_setfield(L, -2, name);
    lua_pop(L, 2);
}

void Binding::replace(lua_State* L, const char* name, lua_CFunction opener) {
    lua_getfield(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
    const bool added = lua_getfield(L, -1, name) != LUA_TNIL;
    lua_pop(L, 2);
    if (!added) {
        throw std::runtime_error("The Lua module \"" + std::string(name) + "\" cannot replace a module of the engine, because no module of the engine has its name. Add it as a module of its own.");
    }

    pushOpener(L, name, opener);
    ModuleReplacement::push(L, name);
    lua_pop(L, 1);
    ModuleReplacement::setLoader(L, name);
}

void Binding::pushOpener(lua_State* L, const char* name, lua_CFunction opener) {
    lua_pushstring(L, name);
    lua_pushcfunction(L, opener);
    lua_pushcclosure(L, &native<&openModule>, 2);
}

int Binding::openModule(lua_State* L) {
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, 1);

    MissingMember::guard(L, lua_tostring(L, lua_upvalueindex(1)));
    return 1;
}

void Binding::newModule(lua_State* L, const luaL_Reg* functions) {
    lua_newtable(L);
    luaL_setfuncs(L, functions, 0);
}

} // namespace haylen::lua
