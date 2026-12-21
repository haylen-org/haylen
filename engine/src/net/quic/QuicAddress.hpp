#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace haylen::net {

// The numeric address of an IPv4 or IPv6 host, which QUIC names the two ends of a path by, read from the text that a UDP socket reports for the sender of a datagram or that a name resolves to. An IPv4 address keeps its four bytes at the start.
struct QuicAddress final {
    enum class Family : std::uint8_t {
        V4,
        V6,
    };

    Family family = Family::V4;
    std::array<std::uint8_t, 16> bytes{};

    // Reads an address such as "192.168.0.2" or "::1", and answers none for a name or a text that is no address.
    [[nodiscard]] static std::optional<QuicAddress> parse(std::string_view text) noexcept;

    // Writes the address as text, an IPv6 address as its eight groups, which a UDP socket sends to.
    [[nodiscard]] std::string toText() const;

    [[nodiscard]] friend bool operator==(const QuicAddress&, const QuicAddress&) = default;

  private:
    [[nodiscard]] static std::optional<QuicAddress> parseV4(std::string_view text) noexcept;
    [[nodiscard]] static std::optional<QuicAddress> parseV6(std::string_view text) noexcept;
    [[nodiscard]] static std::optional<std::uint16_t> parseGroup(std::string_view text) noexcept;
};

} // namespace haylen::net
