#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"
#include "support/AllocationTracker.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

class LocalNetworkTest : public ::testing::Test {
  public:
    // The local network as a transport of the contract suite, with latency, jitter and loss, which each step moves by 10 milliseconds.
    class Harness final : public PeerMembersHarness {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "LocalNetwork";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(network->addPeer(Peer::Role::Server));
            for (std::size_t index = 0; index < clients; ++index) {
                peers.push_back(network->addPeer(Peer::Role::Client));
            }

            return peers;
        }

        [[nodiscard]] std::vector<Peer> startMembers(std::size_t count) override {
            std::vector<Peer> peers;
            for (std::size_t index = 0; index < count; ++index) {
                peers.push_back(network->addPeer(Peer::Role::Member));
            }

            return peers;
        }

        void step() override {
            network->advance(0.01);
        }

      private:
        std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.03, .jitter = 0.02, .loss = 0.2F, .seed = 7});
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

    [[nodiscard]] static std::unique_ptr<PeerMembersHarness> makeMembersHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // The message of the refusal of an action, or an empty text when the action goes through.
    [[nodiscard]] static std::string refusalOf(const std::function<void()>& action) {
        try {
            action();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // The texts of the messages that a peer received, in the order they arrived.
    [[nodiscard]] static std::vector<std::string> readTexts(const Peer& peer) {
        std::vector<std::string> texts;
        // clang-format off
        peer.receive([&texts](const Peer::Event& event) {
            if (event.kind == Peer::EventKind::Received) {
                texts.emplace_back(reinterpret_cast<const char*>(event.data.data()), event.data.size());
            }
        });
        // clang-format on
        return texts;
    }

    // Sends 16 messages each way, carries them and answers how many arrived.
    [[nodiscard]] static std::size_t exchange(LocalNetwork& network, const Peer& server, const Peer& client, std::span<const std::byte> data) {
        for (int index = 0; index < 16; ++index) {
            client.send(server.getLocalPlayer(), Peer::Channel::Unreliable, data);
            server.send(client.getLocalPlayer(), Peer::Channel::ReliableOrdered, data);
        }

        network.advance(0.05);
        std::size_t received = 0;
        const auto count = [&received](const Peer::Event& event) { received += event.kind == Peer::EventKind::Received ? 1 : 0; };
        server.receive(count);
        client.receive(count);
        return received;
    }

    [[nodiscard]] static std::vector<std::string> sendUnreliable(std::uint64_t seed) {
        const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.05, .jitter = 0.04, .loss = 0.5F, .seed = seed});
        const Peer first = network->addPeer(Peer::Role::Member);
        const Peer second = network->addPeer(Peer::Role::Member);
        for (int index = 0; index < 64; ++index) {
            first.send(second.getLocalPlayer(), Peer::Channel::Unreliable, PeerHarness::bytesOf(std::to_string(index)));
        }

        network->advance(1.0);
        return readTexts(second);
    }
};

INSTANTIATE_TEST_SUITE_P(LocalNetwork, PeerContractTest, ::testing::Values(&LocalNetworkTest::makeHarness));
INSTANTIATE_TEST_SUITE_P(LocalNetwork, PeerMembersContractTest, ::testing::Values(&LocalNetworkTest::makeMembersHarness));

TEST_F(LocalNetworkTest, DeliversAMessageOnceItsLatencyPassed) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.1});
    const Peer server = network->addPeer(Peer::Role::Server);
    const Peer client = network->addPeer(Peer::Role::Client);
    client.send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Hello."));

    network->advance(0.09);
    EXPECT_TRUE(readTexts(server).empty());
    network->advance(0.02);
    EXPECT_EQ(readTexts(server), std::vector<std::string>{"Hello."});
    EXPECT_DOUBLE_EQ(server.getStats(client.getLocalPlayer()).roundTrip, 0.2);
}

TEST_F(LocalNetworkTest, LosesAndDelaysTheSameMessagesForTheSameSeed) {
    const std::vector<std::string> first = sendUnreliable(11);
    EXPECT_EQ(sendUnreliable(11), first);
    EXPECT_LT(first.size(), 64U);
    EXPECT_GT(first.size(), 0U);
    EXPECT_NE(sendUnreliable(12), first);
}

TEST_F(LocalNetworkTest, DropsTheMessagesOnTheWayToAPlayerThatLeft) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.1});
    const Peer server = network->addPeer(Peer::Role::Server);
    std::vector<Peer> clients;
    clients.push_back(network->addPeer(Peer::Role::Client));
    network->advance(0.2);
    static_cast<void>(readTexts(server));

    clients[0].send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Late."));
    clients.clear();
    network->advance(0.2);
    EXPECT_TRUE(readTexts(server).empty());
}

TEST_F(LocalNetworkTest, SendsToAPlayerThatLeftUntilItHearsSo) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.1});
    const Peer server = network->addPeer(Peer::Role::Server);
    std::vector<Peer> clients;
    clients.push_back(network->addPeer(Peer::Role::Client));
    clients.push_back(network->addPeer(Peer::Role::Client));
    const std::uint32_t leaving = clients[1].getLocalPlayer();
    network->advance(0.2);
    static_cast<void>(readTexts(server));

    // The server cannot know yet that a client left or that the other one disconnected, so what it sends them is lost.
    const std::vector<std::byte> data = PeerHarness::bytesOf("State.");
    clients.pop_back();
    clients[0].disconnect(server.getLocalPlayer());
    EXPECT_NO_THROW(server.send(leaving, Peer::Channel::Unreliable, data));
    EXPECT_NO_THROW(server.send(clients[0].getLocalPlayer(), Peer::Channel::ReliableOrdered, data));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { clients[0].send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, data); }), "notFound");

    network->advance(0.2);
    std::size_t left = 0;
    server.receive([&left](const Peer::Event& event) { left += event.kind == Peer::EventKind::Left ? 1 : 0; });
    EXPECT_EQ(left, 2U);
    EXPECT_TRUE(readTexts(clients[0]).empty());
    EXPECT_EQ(test::ContractFailure::codeOf([&] { server.send(leaving, Peer::Channel::Unreliable, data); }), "notFound");
}

TEST_F(LocalNetworkTest, CarriesNoMoreThanItsBandwidth) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.bandwidth = 1000});
    const Peer first = network->addPeer(Peer::Role::Member);
    const Peer second = network->addPeer(Peer::Role::Member);
    const std::vector<std::byte> data(500, std::byte{1});
    for (int index = 0; index < 4; ++index) {
        first.send(second.getLocalPlayer(), Peer::Channel::ReliableOrdered, data);
        first.send(second.getLocalPlayer(), Peer::Channel::Unreliable, data);
    }

    // Each unreliable message past the first one would wait longer than the network holds it.
    network->advance(1.01);
    EXPECT_EQ(readTexts(second).size(), 2U);
    network->advance(2.0);
    EXPECT_EQ(readTexts(second).size(), 3U);
}

TEST_F(LocalNetworkTest, RefusesOptionsOutOfTheirRanges) {
    EXPECT_EQ(refusalOf([] { static_cast<void>(LocalNetwork::create({.latency = -1.0})); }), "A local network needs a latency and a jitter of 0 seconds or more.");
    EXPECT_EQ(refusalOf([] { static_cast<void>(LocalNetwork::create({.loss = 1.0F})); }), "A local network needs a loss from 0 up to below 1.");
    EXPECT_EQ(refusalOf([] { static_cast<void>(LocalNetwork::create({.maxUnreliableSize = 0})); }), "A local network needs messages of 1 byte or more on every channel.");
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    EXPECT_EQ(refusalOf([&network] { network->advance(-0.5); }), "A local network advances by a finite step of 0 seconds or more.");
}

TEST_F(LocalNetworkTest, HoldsAServerWithItsClientsOrMembers) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    EXPECT_EQ(refusalOf([&network] { static_cast<void>(network->addPeer(Peer::Role::Client)); }), "A client joins a local network that holds a server, so add the server first.");
    const Peer server = network->addPeer(Peer::Role::Server);
    EXPECT_EQ(refusalOf([&network] { static_cast<void>(network->addPeer(Peer::Role::Server)); }), "A local network holds one server at most.");
    EXPECT_EQ(refusalOf([&network] { static_cast<void>(network->addPeer(Peer::Role::Member)); }), "A local network holds a server with its clients or members, never both.");
}

TEST_F(LocalNetworkTest, SendsCarriesAndReceivesWithoutAllocatingOnceWarm) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.02, .jitter = 0.01});
    const Peer server = network->addPeer(Peer::Role::Server);
    const Peer client = network->addPeer(Peer::Role::Client);
    const std::vector<std::byte> data = PeerHarness::bytesOf("A state of 32 bytes for a frame.");
    for (int warm = 0; warm < 4; ++warm) {
        static_cast<void>(exchange(*network, server, client, data));
    }

    const test::AllocationTracker tracker;
    const std::size_t received = exchange(*network, server, client, data);
    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(received, 32U);
}

} // namespace haylen::net
