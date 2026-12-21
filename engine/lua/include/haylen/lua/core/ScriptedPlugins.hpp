// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `720f72b43e5b1468aec48881cd6bec415752324f9aa07d9f3a37050b8b98181d`.
#pragma once

#include <lua.hpp>

#include <deque>
#include <exception>
#include <string>
#include <string_view>

#include "haylen/core/PluginsProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of `haylen.core.Plugins` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The plugins of the plugin set of the process and of the engine, in the order they start.
class ScriptedPlugins final : public haylen::core::PluginsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPlugins() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.core.Plugins";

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
        texts.clear();
        haylen::core::PluginsClient::Info result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = readPluginsInfo(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] haylen::core::PluginsClient::Info readPluginsInfo(lua_State* L, int index) {
        haylen::core::PluginsClient::Info result;
        lua_getfield(L, index, "id");
        if (!lua_isnil(L, -1)) {
            result.id = texts.emplace_back(haylen::lua::Stack::read<std::string>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "name");
        if (!lua_isnil(L, -1)) {
            result.name = texts.emplace_back(haylen::lua::Stack::read<std::string>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "version");
        if (!lua_isnil(L, -1)) {
            result.version = texts.emplace_back(haylen::lua::Stack::read<std::string>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "scope");
        if (!lua_isnil(L, -1)) {
            result.scope = haylen::lua::Stack::read<haylen::core::PluginsClient::Scope>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "started");
        if (!lua_isnil(L, -1)) {
            result.started = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    std::deque<std::string> texts;
};

} // namespace haylen::lua::core
