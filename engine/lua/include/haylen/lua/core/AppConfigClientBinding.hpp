// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6c3f5a5feeb3506c58a96f375e54100553a38d51be6a1411a993a525ce9ef170`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/AppConfigClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.AppConfig` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sections of `haylen.json` that the plugins of the app read, which the `sections` of their `plugin.json` and the sections that their definitions read name, as the engine read them when the app started.
class AppConfigClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.AppConfig";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getSection", &getSection},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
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
