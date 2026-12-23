#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

struct lua_State;

namespace haylen::lua::net {

// Adds the functions of connect tokens to `haylen.net`: `tokenKeys`, which makes the key pair of a backend, `connectToken`, which signs a token for a player, and `verifyConnectToken`, which reads the claims of a token that a key signed. Keys and tokens are strings of bytes.
class ConnectTokenBinding final {
  public:
    using Key = std::array<std::uint8_t, 32>;

    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Reads a key of 32 bytes from a string, and raises an error that names the option or argument otherwise.
    [[nodiscard]] static Key toKey(std::string_view bytes, std::string_view name);

    // Pushes the table `{secretKey = bytes, publicKey = bytes}`.
    static void pushKeyPair(lua_State* L, std::span<const std::uint8_t> secretKey, std::span<const std::uint8_t> publicKey);

  private:
    static constexpr std::array<std::string_view, 3> kTokenOptions{"server", "expiresIn", "data"};
    // The most seconds that a token lasts, 100 years.
    static constexpr double kLongestLife = 3155760000.0;

    static int tokenKeys(lua_State* L);
    static int connectToken(lua_State* L);
    static int verifyConnectToken(lua_State* L);
};

} // namespace haylen::lua::net
