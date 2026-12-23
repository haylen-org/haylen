#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "net/NetworkAddress.hpp"

namespace haylen::net {

// The address and the port that a UDP socket sends to, as the network sees them.
struct NetworkEndpoint final {
    NetworkAddress address;
    std::uint16_t port = 0;

    // Reads an endpoint such as "203.0.113.7:4000" or "[2001:db8::1]:4000", and answers none for a name or a port that nothing sends to.
    [[nodiscard]] static std::optional<NetworkEndpoint> parse(std::string_view text) noexcept;

    [[nodiscard]] std::string toText() const;

    [[nodiscard]] friend bool operator==(const NetworkEndpoint&, const NetworkEndpoint&) = default;
};

} // namespace haylen::net
