// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `65d9de718655d719061432e1301b056cd54017a7367c29c19f4a36bb9bff562d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SocketConnectionClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.SocketConnection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One TCP connection of `haylen.platform.Sockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class SocketConnectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.SocketConnection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"send", &send},
            {"shutdownSend", &shutdownSend},
            {"close", &close},
            {"getBufferedAmount", &getBufferedAmount},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto data = haylen::lua::ContractValues::readBytes(L, 2, storage);
            client.send(data);
            return 0;
        });
        // clang-format on
    }

    static int shutdownSend(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.shutdownSend();
            return 0;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.close();
            return 0;
        });
        // clang-format on
    }

    static int getBufferedAmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBufferedAmount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
