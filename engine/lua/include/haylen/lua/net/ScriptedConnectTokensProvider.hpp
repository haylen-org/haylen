// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1d098f56f1ccacea5361d5556a848918fe7fd88e3d7d136f0339c0d975b684dc`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/ConnectTokensClient.hpp"
#include "haylen/net/ConnectTokensProvider.hpp"
#include "haylen/net/KeyPair.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.ConnectTokens` that a Lua table gives, calling the method of the table with the name of each function. The connect tokens of UDP sessions, which the backend of a game signs with its Ed25519 key to let one player join one server for a short time, and which a server with a `tokenKey` asks its clients for. A backend that runs the engine makes them here, and one in any other language writes the same bytes.
class ScriptedConnectTokensProvider final : public haylen::net::ConnectTokensProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConnectTokensProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.ConnectTokens";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"makeKeyPair", "sign", "verify"});
    }

    [[nodiscard]] haylen::net::KeyPair makeKeyPair() override {
        results.clear();
        haylen::net::KeyPair result{};
        // clang-format off
        runMethod("makeKeyPair", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readNetKeyPair(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::span<const std::byte> sign(std::span<const std::byte> secretKey, const haylen::net::ConnectTokensClient::TokenOptions& options) override {
        results.clear();
        std::span<const std::byte> result{};
        // clang-format off
        runMethod("sign", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, secretKey);
            pushNetConnectTokensTokenOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::ContractValues::readBytes(L, -1, results);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::net::ConnectTokensClient::Claims verify(std::span<const std::byte> token, std::span<const std::byte> publicKey) override {
        results.clear();
        haylen::net::ConnectTokensClient::Claims result{};
        // clang-format off
        runMethod("verify", [&](lua_State* L) {
            haylen::lua::ContractValues::pushBytes(L, token);
            haylen::lua::ContractValues::pushBytes(L, publicKey);
            callMethod(L, 2, 1);
            result = readNetConnectTokensClaims(L, -1, results);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushNetConnectTokensTokenOptions(lua_State* L, const haylen::net::ConnectTokensClient::TokenOptions& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.server);
        lua_setfield(L, -2, "server");
        haylen::lua::Stack::push(L, value.expiresIn);
        lua_setfield(L, -2, "expiresIn");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
    }

    [[nodiscard]] static haylen::net::ConnectTokensClient::Claims readNetConnectTokensClaims(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::ConnectTokensClient::Claims result;
        haylen::lua::ContractValues::readField(L, table, "server", [&] { result.server = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "expiresAt", [&] { result.expiresAt = haylen::lua::Stack::read<std::int64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::net::KeyPair readNetKeyPair(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::KeyPair result;
        haylen::lua::ContractValues::readField(L, table, "secretKey", [&] { result.secretKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "publicKey", [&] { result.publicKey = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::net
