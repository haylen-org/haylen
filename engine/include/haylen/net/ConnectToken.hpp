#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::net {

// The connect token of a UDP session, which the backend of a game signs with its Ed25519 key to let one player join one server for a short time, and which the server checks with the public key of the backend before it keeps anything of the player. A token names the server it is for, the Unix time in seconds when it expires, a random nonce that a server takes once, and data of the backend that the server hands the app, such as the account of the player. Its bytes are the version 1, the expiry as a signed 64-bit integer, the nonce of 16 bytes, the size of the server name in one byte and the name in UTF-8, the size of the data in two bytes and the data, and the signature of 64 bytes over every byte before it, every integer in little-endian order, so a backend in any language writes them.
class ConnectToken final {
  public:
    ConnectToken() = delete;

    static constexpr std::uint8_t kVersion = 1;
    static constexpr std::size_t kKeySize = 32;
    static constexpr std::size_t kNonceSize = 16;
    static constexpr std::size_t kSignatureSize = 64;
    static constexpr std::size_t kMaxServerSize = 255;
    static constexpr std::size_t kMaxSize = 1024;
    static constexpr std::size_t kMaxDataSize = kMaxSize - 1 - 8 - kNonceSize - 1 - kMaxServerSize - 2 - kSignatureSize;

    using Key = std::array<std::uint8_t, kKeySize>;

    // The secret key signs tokens and stays on the backend, and the public key goes to the servers that check them.
    struct KeyPair {
        Key secretKey{};
        Key publicKey{};
    };

    // What a token says: the name of the server that it lets the player join, the Unix time in seconds when it expires, and bytes of the backend.
    struct Options {
        std::string_view server;
        std::int64_t expiresAt = 0;
        std::span<const std::byte> data{};
    };

    struct Claims {
        std::string server;
        std::int64_t expiresAt = 0;
        std::array<std::uint8_t, kNonceSize> nonce{};
        std::vector<std::byte> data;
    };

    [[nodiscard]] static KeyPair makeKeyPair();

    // Signs a token with a nonce of random bytes. Throws `std::invalid_argument` for an empty server name or one longer than 255 bytes, and for data larger than `kMaxDataSize` bytes.
    [[nodiscard]] static std::vector<std::byte> sign(const Key& secretKey, const Options& options);

    // The Unix time in seconds that lies the given seconds after the time of the system, for the `expiresAt` of a token. Throws `std::invalid_argument` for a time that is not above 0 and at most 100 years.
    [[nodiscard]] static std::int64_t getExpiry(double expiresIn);

    // Answers the claims of a token whose signature the public key verifies, and nothing for a token that breaks the form or that another key signed. The expiry and the server are left to the caller.
    [[nodiscard]] static std::optional<Claims> verify(std::span<const std::byte> token, const Key& publicKey);

  private:
    // The seconds of 100 years.
    static constexpr double kLongestLife = 3155760000.0;
};

} // namespace haylen::net
