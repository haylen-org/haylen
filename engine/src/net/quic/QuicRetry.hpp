#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <ngtcp2/ngtcp2.h>

#include "net/NetworkAddress.hpp"

namespace haylen::net {

// Asks a client to confirm its address before a server keeps anything of it, with the Retry packet of QUIC: the client sends its first datagram again with the token of the packet, which only the address that the packet went to receives. The token holds everything that the server needs later, sealed with a secret of this object, so a flood of first datagrams from false addresses leaves nothing behind.
class QuicRetry final {
  public:
    // What the first datagram of a client says of its address: it holds no token, a token that confirms the address, with the connection ID that the client picked at first, or a token of a Retry packet that does not hold for the address, that ran out or that another server made.
    struct Reading {
        enum class Token : std::uint8_t {
            Missing,
            Confirmed,
            Refused,
        };

        Token token = Token::Missing;
        ngtcp2_cid original{};
    };

    // Makes the secret. Throws `std::runtime_error` when the system hands out no random numbers.
    QuicRetry();

    // Reads the token of a first datagram that came from the address and the port, or answers nothing for a datagram that starts no connection.
    [[nodiscard]] std::optional<Reading> read(const NetworkAddress& address, int port, std::span<const std::byte> datagram) const;

    // The Retry packet that answers a first datagram, or none for a datagram that starts no connection.
    [[nodiscard]] std::vector<std::byte> write(const NetworkAddress& address, int port, std::span<const std::byte> datagram) const;

  private:
    // The time that a client has to come back with its token, far longer than a round trip of any network.
    static constexpr ngtcp2_duration kTokenTime = 10 * NGTCP2_SECONDS;

    std::array<std::uint8_t, 32> secret{};
};

} // namespace haylen::net
