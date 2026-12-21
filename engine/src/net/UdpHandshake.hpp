#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "net/UdpProtocol.hpp"

namespace haylen::net {

// The cryptography of the handshake of a UDP session, all of it from Monocypher. Both sides agree a secret with X25519 between their ephemeral keys, and with the static key of the server when the client knows it, and hash the secrets with both ephemeral keys into the key of each direction and the key that resumes the connection. The cookie that proves the address of a client is a hash of the address and the ephemeral key of the client under a secret of the server, so the server checks it without keeping anything.
class UdpHandshake final {
  public:
    UdpHandshake() = delete;

    using Key = UdpProtocol::Key;

    struct Keys {
        Key client{};
        Key server{};
        Key resume{};
    };

    // Fills a key with random bytes of the system.
    [[nodiscard]] static Key makeRandomKey();
    [[nodiscard]] static Key getPublicKey(const Key& secretKey) noexcept;

    // Answers the secret that X25519 agrees between a secret key and the public key of the other side, and nothing for a public key of a small order, whose secret is all zeros and so no secret.
    [[nodiscard]] static std::optional<Key> exchange(const Key& secretKey, const Key& publicKey) noexcept;

    [[nodiscard]] static Keys deriveKeys(const Key& ephemeralSecret, const std::optional<Key>& staticSecret, const Key& clientEphemeral, const Key& serverEphemeral) noexcept;
    [[nodiscard]] static UdpProtocol::Cookie makeCookie(const Key& secret, std::uint64_t window, std::string_view host, int port, const Key& ephemeral) noexcept;
    [[nodiscard]] static UdpProtocol::Proof makeProof(const Key& resumeKey, const Key& ephemeral) noexcept;

    // Compares in a time that does not depend on where the values differ.
    [[nodiscard]] static bool isEqual(const UdpProtocol::Cookie& value, const UdpProtocol::Cookie& other) noexcept;
    [[nodiscard]] static bool isEqual(const UdpProtocol::Proof& value, const UdpProtocol::Proof& other) noexcept;

    // Seals the welcome of an accept with the key of the server and the counter 0, which no packet of a connection takes, so the header of the accept is authenticated with it.
    static void sealWelcome(const Key& key, std::span<const std::byte> header, std::span<const std::byte> welcome, std::span<std::byte> sealed) noexcept;
    [[nodiscard]] static bool openWelcome(const Key& key, std::span<const std::byte> header, std::span<const std::byte> sealed, std::span<std::byte> welcome) noexcept;
};

} // namespace haylen::net
