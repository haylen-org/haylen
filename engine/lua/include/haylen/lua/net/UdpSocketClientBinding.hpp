// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f8a3b438449e0ae297746f85c5fed2539fc496a41d53d87dd021e5c185510d4e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/UdpSocketClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.UdpSocket` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One UDP socket that `Sockets` opened, which sends datagrams to any host and receives those that reach its port. The one who opened it lets it go once with `release`, which ends the socket without reporting anything more, once the datagrams sent before left, and no call reaches it after that.
class UdpSocketClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.UdpSocket";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"getState", &getState},
            {"getPort", &getPort},
            {"send", &send},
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
            const haylen::net::UdpSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getPort(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::UdpSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getPort();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::UdpSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto port = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto data = haylen::lua::ContractValues::readBytes(L, 4, storage);
            client.send(host, port, data);
            return 0;
        });
        // clang-format on
    }

    static int getBufferedAmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::UdpSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBufferedAmount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::UdpSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.close();
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::UdpSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::net
