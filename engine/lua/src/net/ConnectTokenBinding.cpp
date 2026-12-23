#include "net/ConnectTokenBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/ConnectToken.hpp"
#include "net/Failures.hpp"

namespace haylen::lua::net {

void ConnectTokenBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"tokenKeys", &lua::Binding::native<&Failures::coded<&tokenKeys>>},
        {"connectToken", &lua::Binding::native<&Failures::coded<&connectToken>>},
        {"verifyConnectToken", &lua::Binding::native<&Failures::coded<&verifyConnectToken>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

ConnectTokenBinding::Key ConnectTokenBinding::toKey(std::string_view bytes, std::string_view name) {
    Key key{};
    if (bytes.size() != key.size()) {
        throw std::invalid_argument(std::format("The key \"{}\" holds 32 bytes, and the string has {}.", name, bytes.size()));
    }

    std::ranges::transform(bytes, key.begin(), [](char value) { return static_cast<std::uint8_t>(value); });
    return key;
}

void ConnectTokenBinding::pushKeyPair(lua_State* L, std::span<const std::uint8_t> secretKey, std::span<const std::uint8_t> publicKey) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(secretKey.data()), secretKey.size()));
    lua_setfield(L, -2, "secretKey");
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(publicKey.data()), publicKey.size()));
    lua_setfield(L, -2, "publicKey");
}

int ConnectTokenBinding::tokenKeys(lua_State* L) {
    const haylen::net::ConnectToken::KeyPair pair = haylen::net::ConnectToken::makeKeyPair();
    pushKeyPair(L, pair.secretKey, pair.publicKey);
    return 1;
}

// Signs a token with `connectToken({server = name, expiresIn = seconds, data = bytes}, secretKey)`, which expires the given seconds after the time of the system.
int ConnectTokenBinding::connectToken(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kTokenOptions});
    std::string server;
    double expiresIn = 0.0;
    std::string data;
    fields.read("server", server);
    fields.read("expiresIn", expiresIn);
    fields.read("data", data);
    if (!std::isfinite(expiresIn) || expiresIn <= 0.0 || expiresIn > kLongestLife) {
        throw std::invalid_argument("A connect token needs a time to expire in \"expiresIn\" of more than 0 seconds and at most 100 years.");
    }

    const Key secretKey = toKey(lua::Stack::read<std::string_view>(L, 2), "secretKey");
    const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    const auto expiresAt = now + static_cast<std::int64_t>(std::ceil(expiresIn));
    const std::vector<std::byte> token = haylen::net::ConnectToken::sign(server, expiresAt, std::as_bytes(std::span(data)), secretKey);
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(token.data()), token.size()));
    return 1;
}

// Answers `{server, expiresAt, data}` of a token that the public key signed, or nil for any other string.
int ConnectTokenBinding::verifyConnectToken(lua_State* L) {
    const std::string_view token = lua::Stack::read<std::string_view>(L, 1);
    const Key publicKey = toKey(lua::Stack::read<std::string_view>(L, 2), "publicKey");
    const std::optional<haylen::net::ConnectToken::Claims> claims = haylen::net::ConnectToken::verify(std::as_bytes(std::span(token)), publicKey);
    if (!claims) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 3);
    lua::Stack::push(L, std::string_view(claims->server));
    lua_setfield(L, -2, "server");
    lua::Stack::push(L, claims->expiresAt);
    lua_setfield(L, -2, "expiresAt");
    lua::Stack::push(L, std::string_view(reinterpret_cast<const char*>(claims->data.data()), claims->data.size()));
    lua_setfield(L, -2, "data");
    return 1;
}

} // namespace haylen::lua::net
