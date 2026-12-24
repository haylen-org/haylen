// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eb1ceadb8f362e0077d48c5714660e3dbeb9a9b3937cc7d5e7548bcd07b274d4`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.PeerConnection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One connection of `haylen.platform.PeerConnections`, which signals and sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, so the other side hears it close, and no call reaches it after that.
class PeerConnectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.PeerConnection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"offer", &offer},
            {"signal", &signal},
            {"send", &send},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int offer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::PeerConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.offer();
            return 0;
        });
        // clang-format on
    }

    static int signal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::PeerConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.signal(text);
            return 0;
        });
        // clang-format on
    }

    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::PeerConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto channel = haylen::lua::Stack::read<haylen::platform::PeerConnectionClient::Channel>(L, 2);
            const auto data = haylen::lua::ContractValues::readBytes(L, 3, storage);
            client.send(channel, data);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::PeerConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
