// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d4967306b108ab4066435959150094384512c9291ec39034a30918387a0b6637`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/ConnectTokensClient.hpp"
#include "haylen/net/KeyPair.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.ConnectTokens` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The connect tokens of UDP sessions, which the backend of a game signs with its Ed25519 key to let one player join one server for a short time, and which a server with a `tokenKey` asks its clients for. A backend that runs the engine makes them here, and one in any other language writes the same bytes.
class ConnectTokensClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.ConnectTokens";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"makeKeyPair", &makeKeyPair},
            {"sign", &sign},
            {"verify", &verify},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int makeKeyPair(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::ConnectTokensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.makeKeyPair();
            pushNetKeyPair(L, result);
            return 1;
        });
        // clang-format on
    }

    static int sign(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::ConnectTokensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto secretKey = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto options = readNetConnectTokensTokenOptions(L, 3, storage);
            const auto result = client.sign(secretKey, options);
            haylen::lua::ContractValues::pushBytes(L, result);
            return 1;
        });
        // clang-format on
    }

    static int verify(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::ConnectTokensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto token = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto publicKey = haylen::lua::ContractValues::readBytes(L, 3, storage);
            const auto result = client.verify(token, publicKey);
            pushNetConnectTokensClaims(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushNetConnectTokensClaims(lua_State* L, const haylen::net::ConnectTokensClient::Claims& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.server);
        lua_setfield(L, -2, "server");
        haylen::lua::Stack::push(L, value.expiresAt);
        lua_setfield(L, -2, "expiresAt");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
    }

    static void pushNetKeyPair(lua_State* L, const haylen::net::KeyPair& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::ContractValues::pushBytes(L, value.secretKey);
        lua_setfield(L, -2, "secretKey");
        haylen::lua::ContractValues::pushBytes(L, value.publicKey);
        lua_setfield(L, -2, "publicKey");
    }

    [[nodiscard]] static haylen::net::ConnectTokensClient::TokenOptions readNetConnectTokensTokenOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::ConnectTokensClient::TokenOptions result;
        haylen::lua::ContractValues::readField(L, table, "server", [&] { result.server = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "expiresIn", [&] { result.expiresIn = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        return result;
    }
};

} // namespace haylen::lua::net
