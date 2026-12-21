// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `df15fcab61647fba652280aed1646b04dbb24bd5434d317347605ad756801344`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The client of the interface `haylen.lua.Service` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A service that a plugin publishes for scripts.
class ServiceClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.lua.Service";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getInstance", &getInstance},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getInstance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::lua::ServiceClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getInstance();
            haylen::lua::ContractValues::pushInstance(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua
