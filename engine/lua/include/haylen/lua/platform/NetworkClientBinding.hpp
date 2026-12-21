// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c58cb8400a89b194457520e652d49a4fefe6447e2d57a4c995a9511aeb02e1c3`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NetworkClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Network` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What the platform tells of the network of the app: what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person.
class NetworkClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Network";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getRequirement", &getRequirement},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getRequirement(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NetworkClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRequirement();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
