#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/core/ByteWriter.hpp"
#include "net/NetworkEndpoint.hpp"

namespace haylen::net {

// The two messages of STUN, the protocol of RFC 8489, that tell a UDP socket the address and the port that the network outside sees it at: the request for a binding and the answer to it. A request of the engine carries the attribute `SOFTWARE` as padding, so it is never smaller than its answer. The readers treat the bytes as hostile and answer nothing for a message that breaks the form.
class StunMessage final {
  public:
    StunMessage() = delete;

    using Transaction = std::array<std::uint8_t, 12>;

    // The largest answer, which names an IPv6 address. A server answers no smaller request, so it sends nobody more than it received.
    static constexpr std::size_t kMaxAnswerSize = 44;

    [[nodiscard]] static Transaction makeTransaction();

    static void writeRequest(core::ByteWriter& writer, const Transaction& transaction);
    static void writeAnswer(core::ByteWriter& writer, const Transaction& transaction, const NetworkEndpoint& seen);

    // Reads the transaction of a request that is no smaller than the largest answer.
    [[nodiscard]] static std::optional<Transaction> readRequest(std::span<const std::byte> packet) noexcept;

    // Reads the endpoint that the answer to the transaction names.
    [[nodiscard]] static std::optional<NetworkEndpoint> readAnswer(std::span<const std::byte> packet, const Transaction& transaction) noexcept;

  private:
    static constexpr std::uint16_t kRequest = 0x0001;
    static constexpr std::uint16_t kAnswer = 0x0101;
    static constexpr std::uint16_t kXorMappedAddress = 0x0020;
    static constexpr std::uint16_t kSoftware = 0x8022;
    static constexpr std::uint32_t kCookie = 0x2112A442;
    static constexpr std::size_t kHeaderSize = 20;
    static constexpr std::size_t kAttributeHeaderSize = 4;
    static constexpr std::uint8_t kFamilyV4 = 0x01;
    static constexpr std::uint8_t kFamilyV6 = 0x02;

    // Reads the header of a message of the type, whose attributes fill the rest of the packet.
    [[nodiscard]] static std::optional<Transaction> readHeader(std::span<const std::byte> packet, std::uint16_t type) noexcept;
    static void writeHeader(core::ByteWriter& writer, std::uint16_t type, std::size_t size, const Transaction& transaction);

    // Masks or unmasks an address with the cookie and the transaction, which keeps a router from rewriting it.
    [[nodiscard]] static NetworkAddress mask(const NetworkAddress& address, const Transaction& transaction) noexcept;
};

} // namespace haylen::net
