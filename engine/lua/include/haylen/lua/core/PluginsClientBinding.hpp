// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9853920264cf14981a01aa6a52b96d7c4b6ba9bebb9b37670040d8e1f3de1599`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/PluginsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Plugins` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The plugins of the plugin set of the process and of the engine, in the order they start.
class PluginsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Plugins";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"getCount", &getCount},
            {"describe", &describe},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::PluginsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::PluginsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.describe(index);
            pushCorePluginsInfo(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCorePluginsInfo(lua_State* L, const haylen::core::PluginsClient::Info& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.version);
        lua_setfield(L, -2, "version");
        haylen::lua::Stack::push(L, value.scope);
        lua_setfield(L, -2, "scope");
        haylen::lua::Stack::push(L, value.started);
        lua_setfield(L, -2, "started");
    }
};

} // namespace haylen::lua::core
