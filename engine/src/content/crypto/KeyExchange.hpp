#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace haylen::content {

// X25519, which two sides agree a secret with by sending each other their public keys alone.
class KeyExchange final {
  public:
    static constexpr std::size_t kKeySize = 32;

    using Key = std::array<std::uint8_t, kKeySize>;

    KeyExchange() = delete;

    [[nodiscard]] static Key getPublicKey(const Key& secretKey) noexcept;

    // Answers the secret that a secret key and the public key of the other side agree, and nothing for a public key of a small order, whose secret is all zeros and so no secret.
    [[nodiscard]] static std::optional<Key> agree(const Key& secretKey, const Key& publicKey) noexcept;
};

} // namespace haylen::content
