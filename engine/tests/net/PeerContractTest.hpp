#pragma once

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/net/Peer.hpp"
#include "net/PeerHarness.hpp"

namespace haylen::net {

// The suite that every peer passes, of the engine and of plugins, which `PeerContractTests.cpp` holds and each transport instantiates with its harness.
class PeerContractTest : public ::testing::TestWithParam<PeerHarness::Factory> {
  protected:
    // An event that a peer received, with a copy of its bytes.
    struct Received {
        Peer::EventKind kind = Peer::EventKind::Received;
        std::uint32_t player = 0;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::string data;
    };

    // The steps that a wait takes at most before the test fails.
    static constexpr int kMaxSteps = 2000;
    // The steps that a test lets pass for messages that may never arrive.
    static constexpr int kSettleSteps = 200;

    void SetUp() override {
        harness = GetParam()();
    }

    // Steps the transport until the peer received the count of events, and fails the test once the bound runs out.
    [[nodiscard]] std::vector<Received> waitFor(const Peer& peer, std::size_t count) {
        std::vector<Received> events;
        for (int step = 0; step < kMaxSteps && events.size() < count; ++step) {
            harness->step();
            take(peer, events);
        }

        EXPECT_EQ(events.size(), count);
        return events;
    }

    // Steps the transport for the settling steps and answers every event that the peer received meanwhile.
    [[nodiscard]] std::vector<Received> settle(const Peer& peer) {
        std::vector<Received> events;
        for (int step = 0; step < kSettleSteps; ++step) {
            harness->step();
            take(peer, events);
        }

        return events;
    }

    static void take(const Peer& peer, std::vector<Received>& events) {
        // clang-format off
        peer.receive([&events](const Peer::Event& event) {
            const std::string data(reinterpret_cast<const char*>(event.data.data()), event.data.size());
            events.push_back(Received{.kind = event.kind, .player = event.player, .channel = event.channel, .data = data});
        });
        // clang-format on
    }

    // Starts a session and lets every peer hear the others join, so a test starts from a session that is up.
    [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) {
        std::vector<Peer> peers = harness->startServer(clients);
        (void)waitFor(peers.front(), clients);
        for (std::size_t index = 1; index < peers.size(); ++index) {
            (void)waitFor(peers[index], 1);
        }

        return peers;
    }

    [[nodiscard]] static std::vector<std::byte> bytesOf(std::string_view text) {
        const auto* first = reinterpret_cast<const std::byte*>(text.data());
        return {first, first + text.size()};
    }

    std::unique_ptr<PeerHarness> harness;
};

} // namespace haylen::net
