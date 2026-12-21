#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <vector>

#include "net/PeerMembersContractTest.hpp"

namespace haylen::net {

TEST_P(PeerMembersContractTest, JoinsEveryMemberToEveryOther) {
    const std::vector<Peer> peers = harness->startMembers(3);
    ASSERT_EQ(peers.size(), 3U);
    for (const Peer& peer : peers) {
        EXPECT_EQ(peer.getRole(), Peer::Role::Member);
        std::set<std::uint32_t> joined;
        for (const Received& join : harness->waitFor(peer, 2)) {
            EXPECT_EQ(join.kind, Peer::EventKind::Joined);
            joined.insert(join.player);
        }

        EXPECT_EQ(joined.size(), 2U);
        EXPECT_FALSE(joined.contains(peer.getLocalPlayer()));
    }
}

} // namespace haylen::net
