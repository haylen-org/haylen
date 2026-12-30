#pragma once

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/net/Peer.hpp"

namespace haylen::net {

// The sessions of peers of one transport that the contract suite `PeerContractTest` runs against, with the waits that the suite uses. Each transport of the engine, and each peer of a plugin, implements one for its own peers.
class PeerHarness {
  public:
    using Factory = std::unique_ptr<PeerHarness> (*)();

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

    virtual ~PeerHarness() = default;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // Starts a session of a server and its clients, with the server first.
    [[nodiscard]] virtual std::vector<Peer> startServer(std::size_t clients) = 0;

    // Lets the transport carry what its peers sent for one step, which the suite repeats until what it waits for arrives or its bound runs out.
    virtual void step() = 0;

    // Steps the transport until the peer received the count of events, and fails the test once the bound runs out.
    [[nodiscard]] std::vector<Received> waitFor(const Peer& peer, std::size_t count) {
        std::vector<Received> events;
        for (int index = 0; index < kMaxSteps && events.size() < count; ++index) {
            step();
            take(peer, events);
        }

        EXPECT_EQ(events.size(), count);
        return events;
    }

    // Steps the transport for the settling steps and answers every event that the peer received meanwhile.
    [[nodiscard]] std::vector<Received> settle(const Peer& peer) {
        std::vector<Received> events;
        for (int index = 0; index < kSettleSteps; ++index) {
            step();
            take(peer, events);
        }

        return events;
    }

    // Starts a session of a server and its clients and lets every peer hear the others join, so a test starts from a session that is up.
    [[nodiscard]] std::vector<Peer> startSession(std::size_t clients) {
        std::vector<Peer> peers = startServer(clients);
        static_cast<void>(waitFor(peers.front(), clients));
        for (std::size_t index = 1; index < peers.size(); ++index) {
            static_cast<void>(waitFor(peers[index], 1));
        }

        return peers;
    }

    static void take(const Peer& peer, std::vector<Received>& events) {
        // clang-format off
        peer.receive([&events](const Peer::Event& event) {
            const std::string data(reinterpret_cast<const char*>(event.data.data()), event.data.size());
            events.push_back(Received{.kind = event.kind, .player = event.player, .channel = event.channel, .data = data});
        });
        // clang-format on
    }

    // What the joins and leaves of a peer tell about the place of their player.
    [[nodiscard]] static std::vector<std::string> fatesAt(const Peer& peer) {
        std::vector<std::string> fates;
        // clang-format off
        peer.receive([&fates](const Peer::Event& event) {
            if (event.kind == Peer::EventKind::Joined) {
                fates.push_back(event.returned ? "returned" : "joined");
            } else if (event.kind == Peer::EventKind::Left) {
                fates.push_back(event.mayReturn ? "mayReturn" : "left");
            }
        });
        // clang-format on
        return fates;
    }

    [[nodiscard]] static std::vector<std::byte> bytesOf(std::string_view text) {
        const auto* first = reinterpret_cast<const std::byte*>(text.data());
        return {first, first + text.size()};
    }
};

} // namespace haylen::net
