// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3b217bb4f5dc4e15c1402e57874e4d62a9883e530126e05b594ee11b73ceb213`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModuleProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The provider of the interface `haylen.lua.Module` that a Lua table gives, calling the method of the table with the name of each function. A Lua module of a plugin, which the Lua layer builds the first time a script requires it.
class ScriptedModule final : public haylen::lua::ModuleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedModule() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.lua.Module";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string_view getSource() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getSource", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t getFieldCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getFieldCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::lua::ModuleClient::Field getField(std::uint32_t index) override {
        results.clear();
        haylen::lua::ModuleClient::Field result{};
        // clang-format off
        runMethod("getField", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readLuaModuleField(L, -1, results);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::lua::ModuleClient::Field readLuaModuleField(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::lua::ModuleClient::Field result;
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "object");
        if (!lua_isnil(L, -1)) {
            result.object = haylen::lua::ContractValues::readInstance(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua
