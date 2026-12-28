#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/test/FakeNetPeer.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::net {

class PeerWatchTest : public ::testing::Test {
  public:
    // The watched peers of a local network as a transport of the contract suite, which carries at once or through the poor network that the watch simulates.
    template <NetworkConditions::Profile Simulated> class Harness final : public PeerMembersHarness {
      public:
        Harness() {
            watch->setConditions(NetworkConditions::get(Simulated));
        }

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "PeerWatch";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> started;
            started.push_back(watch->watch(network->addPeer(Peer::Role::Server)));
            for (std::size_t index = 0; index < clients; ++index) {
                started.push_back(watch->watch(network->addPeer(Peer::Role::Client)));
            }

            return started;
        }

        [[nodiscard]] std::vector<Peer> startMembers(std::size_t count) override {
            std::vector<Peer> started;
            for (std::size_t index = 0; index < count; ++index) {
                started.push_back(watch->watch(network->addPeer(Peer::Role::Member)));
            }

            return started;
        }

        // A step is long enough for the bandwidth of the poor network to carry the largest messages within the bound of the suite.
        void step() override {
            network->advance(0.1);
            watch->update(watch->getTime() + 0.1);
        }

      private:
        std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
        std::shared_ptr<PeerWatch> watch = PeerWatch::create();
    };

    template <typename Type, NetworkConditions::Profile Simulated> [[nodiscard]] static std::unique_ptr<Type> makeHarness() {
        return std::make_unique<Harness<Simulated>>();
    }

  protected:
    // Two members of a local network without delays, the first of which the watch follows.
    void SetUp() override {
        peers.push_back(watch->watch(network->addPeer(Peer::Role::Member)));
        peers.push_back(network->addPeer(Peer::Role::Member));
        step(0.0);
        static_cast<void>(read(0));
        static_cast<void>(read(1));
    }

    void step(double seconds) {
        network->advance(seconds);
        watch->update(watch->getTime() + seconds);
        network->advance(0.0);
    }

    void send(std::size_t from, std::size_t to, std::string_view text) const {
        peers[from].send(peers[to].getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(text));
    }

    [[nodiscard]] std::vector<std::string> read(std::size_t index) const {
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(peers[index], events);
        std::vector<std::string> texts;
        for (const PeerHarness::Received& event : events) {
            if (event.kind == Peer::EventKind::Received) {
                texts.push_back(event.data);
            }
        }

        return texts;
    }

    [[nodiscard]] std::vector<PeerWatch::Connection> readConnections() const {
        std::vector<PeerWatch::Connection> connections;
        watch->readConnections(connections);
        return connections;
    }

    std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    std::shared_ptr<PeerWatch> watch = PeerWatch::create();
    std::vector<Peer> peers;
};

INSTANTIATE_TEST_SUITE_P(PeerWatch, PeerContractTest, ::testing::Values(&PeerWatchTest::makeHarness<PeerHarness, NetworkConditions::Profile::None>, &PeerWatchTest::makeHarness<PeerHarness, NetworkConditions::Profile::Poor>));
INSTANTIATE_TEST_SUITE_P(PeerWatch, PeerMembersContractTest, ::testing::Values(&PeerWatchTest::makeHarness<PeerMembersHarness, NetworkConditions::Profile::None>, &PeerWatchTest::makeHarness<PeerMembersHarness, NetworkConditions::Profile::Poor>));

TEST_F(PeerWatchTest, HoldsTheMessagesOfAPeerBackInBothDirections) {
    watch->setConditions({.latency = 0.1});
    send(0, 1, "There");
    send(1, 0, "Back");
    step(0.0);
    static_cast<void>(read(0));

    step(0.05);
    EXPECT_TRUE(read(0).empty());
    EXPECT_TRUE(read(1).empty());
    EXPECT_TRUE(watch->hasWaiting());

    step(0.06);
    EXPECT_EQ(read(0), std::vector<std::string>{"Back"});
    EXPECT_EQ(read(1), std::vector<std::string>{"There"});
    EXPECT_FALSE(watch->hasWaiting());
}

// The transport forgets a player before the app hears it leave, and a match that still sends to it in between goes on.
TEST_F(PeerWatchTest, LosesTheMessagesToAPlayerWhoseLeaveIsOnItsWay) {
    watch->setConditions({.latency = 0.1});
    const std::uint32_t player = peers[1].getLocalPlayer();
    peers.pop_back();
    network->advance(0.0);
    static_cast<void>(read(0));

    EXPECT_NO_THROW(peers[0].send(player, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Still there")));
    EXPECT_NEAR(peers[0].getStats(player).roundTrip, 0.2, 0.001);
    EXPECT_NO_THROW(peers[0].disconnect(player));

    step(0.2);
    static_cast<void>(read(0));
    static_cast<void>(read(0));
    EXPECT_THROW(peers[0].send(player, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Gone")), core::ContractError);
}

// An app answers the messages of a list before it comes to the leave at the end of the same list.
TEST_F(PeerWatchTest, AnswersAPlayerThatLeftInTheSameFrame) {
    const std::uint32_t player = peers[1].getLocalPlayer();
    send(1, 0, "Ping");
    network->advance(0.0);
    peers.pop_back();
    network->advance(0.0);
    EXPECT_NO_THROW(peers[0].send(player, Peer::Channel::Unreliable, PeerHarness::bytesOf("Before the app reads")));

    EXPECT_EQ(read(0), std::vector<std::string>{"Ping"});
    EXPECT_NO_THROW(peers[0].send(player, Peer::Channel::Unreliable, PeerHarness::bytesOf("Pong")));

    static_cast<void>(read(0));
    EXPECT_THROW(peers[0].send(player, Peer::Channel::Unreliable, PeerHarness::bytesOf("Gone")), core::ContractError);
}

// A change to a better network never lets a message pass the ones that wait.
TEST_F(PeerWatchTest, KeepsTheOrderOfTheMessagesWhenTheConditionsEnd) {
    watch->setConditions({.latency = 0.1});
    send(0, 1, "First");
    watch->setConditions({});
    send(0, 1, "Second");
    step(0.2);
    EXPECT_EQ(read(1), (std::vector<std::string>{"First", "Second"}));
}

TEST_F(PeerWatchTest, CarriesNoMoreThanTheBandwidth) {
    watch->setConditions({.bandwidth = 1000});
    const std::string half(500, 'a');
    for (int index = 0; index < 4; ++index) {
        send(0, 1, half);
    }

    step(1.01);
    EXPECT_EQ(read(1).size(), 2U);
    step(1.0);
    EXPECT_EQ(read(1).size(), 2U);
}

TEST_F(PeerWatchTest, MeasuresTheConnectionToEveryPlayer) {
    watch->setConditions({.latency = 0.05, .jitter = 0.01, .loss = 0.1F});
    const std::string data(250, 'a');
    for (int index = 0; index < 100; ++index) {
        send(0, 1, data);
        send(1, 0, data);
        send(1, 0, data);
        step(PeerWatch::kMeasureInterval);
        static_cast<void>(read(0));
        static_cast<void>(read(1));
    }

    const std::vector<PeerWatch::Connection> connections = readConnections();
    ASSERT_EQ(connections.size(), 1U);
    EXPECT_EQ(connections[0].localPlayer, peers[0].getLocalPlayer());
    EXPECT_EQ(connections[0].player, peers[1].getLocalPlayer());
    EXPECT_NEAR(connections[0].stats.roundTrip, 0.11, 0.001);
    EXPECT_NEAR(connections[0].stats.loss, 0.1F, 0.001F);
    EXPECT_NEAR(connections[0].jitter, 0.01, 0.001);
    EXPECT_NEAR(connections[0].sentRate, 1000.0, 300.0);
    EXPECT_NEAR(connections[0].receivedRate, 2000.0, 1.0);

    peers.pop_back();
    step(0.1);
    static_cast<void>(read(0));
    step(0.1);
    static_cast<void>(read(0));
    EXPECT_TRUE(readConnections().empty());
}

// A transport that has no room keeps the messages of that player waiting in their order, while those to the other players go on.
TEST_F(PeerWatchTest, HoldsTheMessagesThatABusyTransportRefuses) {
    test::FakeNetPeer transport;
    std::vector<std::string> carried;
    std::size_t room = 1;
    transport.answers.getMaxMessageSize = [](Peer::Channel) { return std::uint64_t{1024}; };
    // clang-format off
    transport.answers.send = [&carried, &room](std::uint32_t player, Peer::Channel, std::span<const std::byte> data) {
        if (player == 2 && room == 0) {
            throw Failure::makeError(Failure::Code::Busy, "The transport has no room.");
        }

        room -= player == 2 ? 1 : 0;
        carried.emplace_back(reinterpret_cast<const char*>(data.data()), data.size());
    };
    // clang-format on
    const Peer peer = watch->watch(Peer(transport.getClient()));
    watch->setConditions({.latency = 0.1});
    for (const std::string_view text : {"First", "Second", "Third"}) {
        peer.send(2, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(text));
    }
    peer.send(3, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Other"));

    step(0.2);
    EXPECT_EQ(carried, (std::vector<std::string>{"First", "Other"}));

    room = 2;
    step(0.01);
    EXPECT_EQ(carried, (std::vector<std::string>{"First", "Other", "Second", "Third"}));
}

// The peer that carries the session of a lobby neither waits nor counts, since the peers of the matches over it do.
TEST_F(PeerWatchTest, LeavesTheCarrierOfAnotherSessionAlone) {
    watch->setCarrier(peers[0]);
    watch->setConditions({.latency = 10.0});
    send(0, 1, "Now");
    step(0.0);
    EXPECT_EQ(read(1), std::vector<std::string>{"Now"});
    EXPECT_TRUE(readConnections().empty());
}

TEST_F(PeerWatchTest, HandsOnWithoutAllocatingOnceWarm) {
    const std::vector<std::byte> data = PeerHarness::bytesOf("A state of 32 bytes for a frame.");
    std::size_t received = 0;
    // clang-format off
    const auto exchange = [this, &data, &received] {
        const auto count = [&received](const Peer::Event&) { ++received; };
        peers[0].send(peers[1].getLocalPlayer(), Peer::Channel::Unreliable, data);
        peers[1].send(peers[0].getLocalPlayer(), Peer::Channel::Unreliable, data);
        step(PeerWatch::kMeasureInterval);
        peers[0].receive(count);
        peers[1].receive(count);
    };
    // clang-format on
    for (int warm = 0; warm < 4; ++warm) {
        exchange();
    }

    received = 0;
    const test::AllocationTracker tracker;
    exchange();
    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(received, 2U);
}

} // namespace haylen::net
