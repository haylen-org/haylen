#pragma once

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/net/Peer.hpp"

namespace haylen::net {

// The sessions of peers of one transport that the contract suite `PeerContractTest` runs against. Each transport of the engine, and each peer of a plugin, implements one for its own peers.
class PeerHarness {
  public:
    using Factory = std::unique_ptr<PeerHarness> (*)();

    virtual ~PeerHarness() = default;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // Starts a session of a server and its clients, with the server first.
    [[nodiscard]] virtual std::vector<Peer> startServer(std::size_t clients) = 0;

    // Starts a session of members that all reach each other.
    [[nodiscard]] virtual std::vector<Peer> startMembers(std::size_t count) = 0;

    // Lets the transport carry what its peers sent for one step, which the suite repeats until what it waits for arrives or its bound runs out.
    virtual void step() = 0;
};

} // namespace haylen::net
