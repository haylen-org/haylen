// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2a555247b56820e6b390e3b57bed37e89599ed95e90c10a9ef63a4e58466a7fe`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/SessionClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Session` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A session of players that `Sessions` opened. It carries nothing until `addPeer` made its peer, which sends and receives the messages, while the session tells what a peer does not: the port, the signals, the failures and the data of the connect tokens. The one who opened it lets it go once with `release`.
class SessionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Session";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"addPeer", &addPeer},
            {"getPort", &getPort},
            {"getCertificateHash", &getCertificateHash},
            {"getTokenData", &getTokenData},
            {"connect", &connect},
            {"signal", &signal},
            {"receive", &receive},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int addPeer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.addPeer();
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Peer");
            return 1;
        });
        // clang-format on
    }

    static int getPort(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getPort();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCertificateHash(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCertificateHash();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTokenData(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getTokenData(player);
            haylen::lua::ContractValues::pushBytes(L, result);
            return 1;
        });
        // clang-format on
    }

    static int connect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.connect(player);
            return 0;
        });
        // clang-format on
    }

    static int signal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.signal(player, text);
            return 0;
        });
        // clang-format on
    }

    static int receive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto events = haylen::lua::ContractValues::readSink(L, 2, &pushCNetSessionEvent, storage);
            client.receive(events);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushCNetSessionEvent(lua_State* L, const void* value) {
        pushNetSessionEvent(L, haylen::core::ContractStruct::read<haylen::net::SessionClient::Event>(value));
    }

    static void pushNetSessionEvent(lua_State* L, const haylen::net::SessionClient::Event& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.player);
        lua_setfield(L, -2, "player");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }
};

} // namespace haylen::lua::net
