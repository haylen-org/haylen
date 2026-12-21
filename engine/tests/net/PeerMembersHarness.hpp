#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "net/PeerHarness.hpp"

namespace haylen::net {

// The harness of a transport whose peers also join as members that all reach each other, which the suite `PeerMembersContractTest` runs against.
class PeerMembersHarness : public PeerHarness {
  public:
    using Factory = std::unique_ptr<PeerMembersHarness> (*)();

    // Starts a session of members that all reach each other.
    [[nodiscard]] virtual std::vector<Peer> startMembers(std::size_t count) = 0;
};

} // namespace haylen::net
