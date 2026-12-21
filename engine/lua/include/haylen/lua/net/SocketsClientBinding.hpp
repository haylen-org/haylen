// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d1423f6420c7ac12426b56eb15f9bc137a372e6516d254270f1568c518cfff80`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketsClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Sockets` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
class SocketsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Sockets";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getOpenSocketCount", &getOpenSocketCount},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getOpenSocketCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getOpenSocketCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::net
