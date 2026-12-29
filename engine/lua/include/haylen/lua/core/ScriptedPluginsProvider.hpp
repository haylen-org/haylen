// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5e4f94d7846b279742232e10cf7d866f2c489a03e8bd2b574964b098c57c2a06`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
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

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getCount", "describe"});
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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::PluginsClient::Info result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "version", [&] { result.version = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "scope", [&] { result.scope = haylen::lua::Stack::read<haylen::core::PluginsClient::Scope>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "started", [&] { result.started = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::core
