// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6cbdd99e09e70c2e436d827d169d074f531ccb81aeb297e3dc2f84be896ae7f9`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.WebSocket` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One WebSocket that `Sockets` opened: it sends and receives whole messages, answers the pings of the server and connects again by itself when its options ask for it. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class WebSocketClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.WebSocket";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"getState", &getState},
            {"send", &send},
            {"ping", &ping},
            {"getRoundTrip", &getRoundTrip},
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
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto data = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto kind = haylen::lua::Stack::read<haylen::net::WebSocketClient::MessageKind>(L, 3);
            client.send(data, kind);
            return 0;
        });
        // clang-format on
    }

    static int ping(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto payload = haylen::lua::ContractValues::readBytes(L, 2, storage);
            client.ping(payload);
            return 0;
        });
        // clang-format on
    }

    static int getRoundTrip(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRoundTrip();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBufferedAmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBufferedAmount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto closeCode = haylen::lua::Stack::read<std::int32_t>(L, 2);
            const auto reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.close(closeCode, reason);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::WebSocketClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::net
