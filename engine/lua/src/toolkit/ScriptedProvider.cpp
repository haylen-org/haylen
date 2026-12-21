#include "haylen/lua/ScriptedProvider.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/Log.hpp"

namespace haylen::lua {

void ScriptedProvider::bindTable(Reference value) noexcept {
    state = value.getState();
    table = std::move(value);
}

void ScriptedProvider::unbindTable() noexcept {
    table.reset();
    state = nullptr;
}

lua_State* ScriptedProvider::requireState(const char* function) const {
    if (!table.isValid()) {
        throw std::runtime_error(std::format("The function \"{}\" of the service \"{}\" was called while the Lua part of the plugin that provides it is not running.", function, name));
    }

    return Runtime::getMainThread(table.getState());
}

void ScriptedProvider::pushMethod(lua_State* L, const char* function) const {
    table.push(L);
    lua_getfield(L, -1, function);
    if (!lua_isfunction(L, -1)) {
        throw std::runtime_error(std::format("The table of the service \"{}\" has no function \"{}\". Give the table of the service in the plugin file every function of the service.", name, function));
    }

    lua_insert(L, -2);
}

void ScriptedProvider::callMethod(lua_State* L, int arguments, int results) {
    lua_call(L, arguments + 1, results);
}

// A call that comes while the plugin does not run, before it started or after it stopped, is a mistake of a caller that does not require the service, which the log reports as the development checks of the contract report theirs, since the Lua state that would show it may be gone.
void ScriptedProvider::reportFailure(const std::exception& failure) const noexcept {
    if (state == nullptr) {
        haylen::core::Log::error("{}", failure.what());
        return;
    }

    Runtime::reportError(state, failure);
}

} // namespace haylen::lua
