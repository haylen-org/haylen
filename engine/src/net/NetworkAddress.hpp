#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace haylen::net {

// The numeric address of an IPv4 or IPv6 host, read from the text that a socket reports for the other side or that a name resolves to. An IPv4 address keeps its four bytes at the start.
struct NetworkAddress final {
    enum class Family : std::uint8_t {
        V4,
        V6,
    };

    Family family = Family::V4;
    std::array<std::uint8_t, 16> bytes{};

    // Reads an address such as "192.168.0.2" or "::1", and answers none for a name or a text that is no address.
    [[nodiscard]] static std::optional<NetworkAddress> parse(std::string_view text) noexcept;

    // Writes the address as text, an IPv6 address as its eight groups, which a UDP socket sends to.
    [[nodiscard]] std::string toText() const;

    // The network of one customer of a provider: the first 64 bits of an IPv6 address, or the whole IPv4 address, which one that IPv6 maps becomes too.
    [[nodiscard]] NetworkAddress getNetwork() const noexcept;

    [[nodiscard]] friend bool operator==(const NetworkAddress&, const NetworkAddress&) = default;

  private:
    // The first bytes of an IPv6 address that maps the IPv4 address after them.
    static constexpr std::array<std::uint8_t, 12> kMappedPrefix{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};

    [[nodiscard]] static std::optional<NetworkAddress> parseV4(std::string_view text) noexcept;
    [[nodiscard]] static std::optional<NetworkAddress> parseV6(std::string_view text) noexcept;
    [[nodiscard]] static std::optional<std::uint16_t> parseGroup(std::string_view text) noexcept;
};

} // namespace haylen::net
