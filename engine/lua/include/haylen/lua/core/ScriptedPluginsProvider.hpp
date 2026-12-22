// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `03767fae059748eb2404f4a82f17db2661078640a4b730ef3431cb31ce12319a`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/PluginsClient.hpp"
#include "haylen/core/PluginsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.Plugins` that a Lua table gives, calling the method of the table with the name of each function. The plugins of the plugin set of the process and of the engine, in the order they start.
class ScriptedPluginsProvider final : public haylen::core::PluginsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPluginsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.Plugins";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::core::PluginsClient::Info describe(std::uint32_t index) override {
        results.clear();
        haylen::core::PluginsClient::Info result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readCorePluginsInfo(L, -1, results);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::core::PluginsClient::Info readCorePluginsInfo(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::PluginsClient::Info result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "version");
        if (!lua_isnil(L, -1)) {
            result.version = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scope");
        if (!lua_isnil(L, -1)) {
            result.scope = haylen::lua::Stack::read<haylen::core::PluginsClient::Scope>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "started");
        if (!lua_isnil(L, -1)) {
            result.started = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::core
