#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "content/crypto/Aead.hpp"
#include "net/UdpProtocol.hpp"

namespace haylen::net {

// The seals of one connection of a UDP session: each packet that it sends takes the next counter as its nonce under the key of its direction, with XChaCha20-Poly1305, which authenticates the header and encrypts the rest. A packet that arrives opens only when its tag authenticates it under the key of the other direction and its counter is newer than the oldest of the last 256 counters and arrived once, so a copy of a packet that someone recorded and sends again opens never. Once its buffers have grown, sealing and opening allocate nothing.
class UdpCipher final {
  public:
    using Key = UdpProtocol::Key;

    // What a packet that opened holds: the connection packet that it carried, and whether its counter is the newest so far, which a server takes as the new address of its client.
    struct Opened {
        std::span<const std::byte> packet;
        bool newest = false;
    };

    // The counters behind the newest one that a connection still takes, since the network may reorder packets.
    static constexpr std::uint64_t kReplayWindow = 256;

    UdpCipher(const Key& sendKey, const Key& receiveKey) noexcept;
    ~UdpCipher();

    UdpCipher(const UdpCipher&) = delete;
    UdpCipher& operator=(const UdpCipher&) = delete;

    // Seals a packet of the connection, whose kind and connection open it and become the header of the sealed packet. The bytes stay valid until the next seal.
    [[nodiscard]] std::span<const std::byte> seal(std::span<const std::byte> packet);

    // Opens a sealed packet whose header the session read, and answers nothing for a packet that its tag does not authenticate or whose counter arrived before or is too old. The bytes stay valid until the next opening.
    [[nodiscard]] std::optional<Opened> open(const UdpProtocol::Sealed& header, std::span<const std::byte> packet);

    [[nodiscard]] static content::Aead::Nonce makeNonce(std::uint64_t counter) noexcept;
    [[nodiscard]] static std::span<const std::uint8_t> toUnsigned(std::span<const std::byte> bytes) noexcept;
    [[nodiscard]] static std::span<std::uint8_t> toUnsigned(std::span<std::byte> bytes) noexcept;

  private:
    [[nodiscard]] bool isFresh(std::uint64_t counter) const noexcept;
    void markReceived(std::uint64_t counter) noexcept;

    Key sendKey{};
    Key receiveKey{};
    std::uint64_t sent = 0;
    std::uint64_t newest = 0;

    // The counters from `newest` back that arrived, one bit each, where the bit of a counter is its remainder by the window.
    std::array<std::uint64_t, kReplayWindow / 64> received{};
    std::vector<std::byte> sealed;
    std::vector<std::byte> opened;
};

} // namespace haylen::net
