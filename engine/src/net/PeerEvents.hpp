#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

// The events of a peer that wait for its reader, whose bytes sit in one arena, so a peer that warmed up queues and hands them over without allocating.
class PeerEvents final {
  public:
    void add(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);

    // Adds the join of a player with the numeric address that the transport of a server sees it at.
    void addJoin(std::uint32_t player, std::string_view address);

    // Writes every event added before the call to the sink in its order, while the events that the sink causes wait for the next call.
    void read(HaylenSink sink);

    [[nodiscard]] bool empty() const noexcept {
        return waiting.empty();
    }

    void clear() noexcept;

  private:
    struct Entry {
        Peer::EventKind kind = Peer::EventKind::Received;
        std::uint32_t player = 0;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    std::vector<Entry> waiting;
    std::vector<std::byte> waitingBytes;
    std::vector<Entry> reading;
    std::vector<std::byte> readingBytes;
};

} // namespace haylen::net
