// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4ea564bb7d2537df41be408f73633c5befba472f643abcbacc16b1cec853c8f9`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SocketClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Socket` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One TCP connection that `Sockets` opened, with TLS when its options ask for it, which carries bytes in order both ways. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class SocketClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Socket";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"getState", &getState},
            {"send", &send},
            {"shutdownSend", &shutdownSend},
            {"getBufferedAmount", &getBufferedAmount},
            {"close", &close},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
            const haylen::net::SocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.shutdownSend();
            return 0;
        });
        // clang-format on
    }

    static int getBufferedAmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBufferedAmount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.close();
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::net
