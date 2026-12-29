// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d3ca5e7593361626eee43e65fb3bffd360871f337f7bdafba6f24c653da01eca`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/AppConfigClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.AppConfig` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The settings that `haylen.json` gives the plugins of the app, and its sections that the definitions of plugins read, as the engine read them when the app started.
class AppConfigClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.AppConfig";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"getSettings", &getSettings},
            {"getSection", &getSection},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getSettings(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::AppConfigClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getSettings(plugin);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getSection(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::AppConfigClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getSection(name);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::core
