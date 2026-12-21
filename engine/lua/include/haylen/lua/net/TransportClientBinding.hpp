// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4a6800549b8c34a299bbe6997b76e86a9bf0476b9dddc0029d7fd919e81c4c65`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/TransportClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Transport` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A way to open the peers of sessions of players that a plugin adds to `Transports` under a name, such as the network of a store or the relay of a cloud service, so the code of a game opens its peer by the name of a transport and runs on whichever one the app picks.
class TransportClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Transport";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"open", &open},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::TransportClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto role = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, 2);
            const auto options = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.open(role, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Peer");
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::net
