#include "haylen/lua/ScriptedProvider.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Promise.hpp"

namespace haylen::lua {

void ScriptedProvider::bindTable(Reference value) noexcept {
    mainState = Runtime::getMainThread(value.getState());
    table = std::move(value);
}

void ScriptedProvider::unbindTable() noexcept {
    table.reset();
    mainState = nullptr;
}

lua_State* ScriptedProvider::requireState(const char* function) const {
    if (!table.isValid()) {
        throw std::runtime_error(std::format("The function \"{}\" of the service \"{}\" was called while the Lua part of the plugin that provides it is not running.", function, serviceName));
    }

    return Runtime::getMainThread(table.getState());
}

bool ScriptedProvider::pushMethod(lua_State* L, const char* function) const {
    table.push(L);
    lua_getfield(L, -1, function);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 2);
        return false;
    }

    lua_insert(L, -2);
    return true;
}

void ScriptedProvider::failMissing(const char* function) const {
    throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The table that gives \"{}\" has no function \"{}\". Give the table every function of \"{}\".", serviceName, function, serviceName));
}

void ScriptedProvider::callMethod(lua_State* L, int arguments, int results) {
    lua_call(L, arguments + 1, results);
}

// A copy of the completion, the last argument, waits below the method, so what the method returns completes it once the call returned.
void ScriptedProvider::callCompleting(lua_State* L, int arguments) {
    lua_pushvalue(L, -1);
    lua_insert(L, -(arguments + 3));
    lua_call(L, arguments + 1, 1);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 2);
        return;
    }

    if (Promise::isPromise(L, -1)) {
        lua_getfield(L, -1, "next");
        lua_insert(L, -2);
        lua_pushvalue(L, -3);
        lua_pushcclosure(L, &Binding::native<&complete>, 1);
        lua_call(L, 2, 0);
        lua_pop(L, 1);
        return;
    }

    if (!lua_istable(L, -1)) {
        throw std::runtime_error(std::format("A function that answers through its last argument returned a {}. Return the table of the answer, a promise of it, or nothing once it calls the last argument itself.", luaL_typename(L, -1)));
    }

    lua_call(L, 1, 0);
}

int ScriptedProvider::complete(lua_State* L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushvalue(L, 1);
    lua_call(L, 1, 0);
    return 0;
}

// A call that comes while the plugin does not run, before it started or after it stopped, is a mistake of a caller that does not require the service, which the log reports as the development checks of the contract report theirs, since the Lua state that would show it may be gone.
void ScriptedProvider::reportFailure(const std::exception& failure) const noexcept {
    if (mainState == nullptr) {
        haylen::core::Log::error("{}", failure.what());
        return;
    }

    Runtime::reportError(mainState, failure);
}

} // namespace haylen::lua
