#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "haylen/net/Peer.hpp"

namespace haylen::net {

class UdpConnection;

// The reliable messages of a server that wait for room in the window of a connection, so neither a burst for a new player nor a client that acknowledges nothing raises an error in the code of the server.
class UdpBacklog final {
  public:
    // Hands the message to the connection, or keeps it behind the ones that wait. Returns false once more waits than a server keeps for one client, whose connection then ends.
    [[nodiscard]] bool send(UdpConnection& connection, Peer::Channel channel, std::span<const std::byte> data);

    // Hands the connection the messages that it has room for now.
    void flush(UdpConnection& connection);

  private:
    using Line = std::deque<std::vector<std::byte>>;

    [[nodiscard]] Line& getLine(Peer::Channel channel) noexcept;

    std::array<Line, 2> lines;
    std::uint64_t waitingBytes = 0;
};

} // namespace haylen::net
