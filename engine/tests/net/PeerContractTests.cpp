#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "net/PeerContractTest.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

TEST_P(PeerContractTest, JoinsEveryClientToTheServer) {
    const std::vector<Peer> peers = harness->startServer(2);
    ASSERT_EQ(peers.size(), 3U);
    const Peer& server = peers[0];
    EXPECT_EQ(server.getRole(), Peer::Role::Server);
    EXPECT_GT(server.getLocalPlayer(), 0U);

    std::set<std::uint32_t> clients;
    for (std::size_t index = 1; index < peers.size(); ++index) {
        EXPECT_EQ(peers[index].getRole(), Peer::Role::Client);
        const std::vector<Received> joins = harness->waitFor(peers[index], 1);
        ASSERT_EQ(joins.size(), 1U);
        EXPECT_EQ(joins[0].kind, Peer::EventKind::Joined);
        EXPECT_EQ(joins[0].player, server.getLocalPlayer());
        clients.insert(peers[index].getLocalPlayer());
    }

    std::set<std::uint32_t> joined;
    for (const Received& join : harness->waitFor(server, 2)) {
        EXPECT_EQ(join.kind, Peer::EventKind::Joined);
        joined.insert(join.player);
    }

    EXPECT_EQ(joined, clients);
    EXPECT_FALSE(clients.contains(server.getLocalPlayer()));
}

TEST_P(PeerContractTest, DeliversReliableOrderedMessagesOnceInTheirOrder) {
    const std::vector<Peer> peers = harness->startSession(1);
    for (int index = 0; index < 100; ++index) {
        peers[1].send(peers[0].getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(std::to_string(index)));
    }

    const std::vector<Received> messages = harness->waitFor(peers[0], 100);
    ASSERT_EQ(messages.size(), 100U);
    for (std::size_t index = 0; index < messages.size(); ++index) {
        EXPECT_EQ(messages[index].kind, Peer::EventKind::Received);
        EXPECT_EQ(messages[index].player, peers[1].getLocalPlayer());
        EXPECT_EQ(messages[index].channel, Peer::Channel::ReliableOrdered);
        EXPECT_EQ(messages[index].data, std::to_string(index));
    }
}

TEST_P(PeerContractTest, DeliversReliableUnorderedMessagesOnce) {
    const std::vector<Peer> peers = harness->startSession(1);
    std::multiset<std::string> sent;
    for (int index = 0; index < 100; ++index) {
        sent.insert(std::to_string(index));
        peers[0].send(peers[1].getLocalPlayer(), Peer::Channel::ReliableUnordered, PeerHarness::bytesOf(std::to_string(index)));
    }

    std::multiset<std::string> received;
    for (const Received& message : harness->waitFor(peers[1], 100)) {
        EXPECT_EQ(message.channel, Peer::Channel::ReliableUnordered);
        received.insert(message.data);
    }

    EXPECT_EQ(received, sent);
}

TEST_P(PeerContractTest, DeliversUnreliableMessagesAtMostOnceAndWhole) {
    const std::vector<Peer> peers = harness->startSession(1);
    std::set<std::string> sent;
    for (int index = 0; index < 100; ++index) {
        const std::string text = "Message " + std::to_string(index) + ".";
        sent.insert(text);
        peers[1].send(peers[0].getLocalPlayer(), Peer::Channel::Unreliable, PeerHarness::bytesOf(text));
    }

    std::set<std::string> received;
    for (const Received& message : harness->settle(peers[0])) {
        EXPECT_EQ(message.channel, Peer::Channel::Unreliable);
        EXPECT_TRUE(sent.contains(message.data)) << message.data;
        EXPECT_TRUE(received.insert(message.data).second) << message.data;
    }
}

TEST_P(PeerContractTest, RefusesAPlayerThatItDoesNotReach) {
    const std::vector<Peer> peers = harness->startSession(2);
    const std::vector<std::byte> data = PeerHarness::bytesOf("Hello.");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { peers[1].send(peers[2].getLocalPlayer(), Peer::Channel::ReliableOrdered, data); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { peers[1].send(0, Peer::Channel::ReliableOrdered, data); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { peers[0].send(peers[0].getLocalPlayer(), Peer::Channel::ReliableOrdered, data); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(peers[1].getStats(peers[2].getLocalPlayer())); }), "notFound");
}

TEST_P(PeerContractTest, CarriesTheLargestMessageOfEachChannelAndRefusesALargerOne) {
    const std::vector<Peer> peers = harness->startSession(1);
    for (const Peer::Channel channel : {Peer::Channel::ReliableOrdered, Peer::Channel::ReliableUnordered, Peer::Channel::Unreliable}) {
        const std::uint64_t largest = peers[1].getMaxMessageSize(channel);
        ASSERT_GT(largest, 0U);
        const std::vector<std::byte> fitting(static_cast<std::size_t>(largest), std::byte{7});
        EXPECT_NO_THROW(peers[1].send(peers[0].getLocalPlayer(), channel, fitting));
        const std::vector<std::byte> larger(static_cast<std::size_t>(largest) + 1, std::byte{7});
        EXPECT_EQ(test::ContractFailure::codeOf([&] { peers[1].send(peers[0].getLocalPlayer(), channel, larger); }), "tooLarge");
    }

    std::size_t reliable = 0;
    for (const Received& message : harness->settle(peers[0])) {
        EXPECT_EQ(message.data.size(), peers[1].getMaxMessageSize(message.channel));
        EXPECT_TRUE(std::ranges::all_of(message.data, [](char byte) { return byte == 7; }));
        reliable += message.channel == Peer::Channel::Unreliable ? 0 : 1;
    }

    EXPECT_EQ(reliable, 2U);
}

TEST_P(PeerContractTest, TellsBothSidesThatADisconnectedPlayerLeft) {
    const std::vector<Peer> peers = harness->startSession(1);
    peers[0].disconnect(peers[1].getLocalPlayer());

    const std::vector<Received> server = harness->waitFor(peers[0], 1);
    ASSERT_EQ(server.size(), 1U);
    EXPECT_EQ(server[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(server[0].player, peers[1].getLocalPlayer());

    const std::vector<Received> client = harness->waitFor(peers[1], 1);
    ASSERT_EQ(client.size(), 1U);
    EXPECT_EQ(client[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(client[0].player, peers[0].getLocalPlayer());

    // A message may still be lost instead of refused until the next call of `receive`.
    EXPECT_TRUE(harness->settle(peers[0]).empty());
    EXPECT_TRUE(harness->settle(peers[1]).empty());
    EXPECT_EQ(test::ContractFailure::codeOf([&] { peers[1].send(peers[0].getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Hello.")); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { peers[0].send(peers[1].getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Hello.")); }), "notFound");
}

TEST_P(PeerContractTest, TellsTheOthersThatAReleasedPeerLeft) {
    std::vector<Peer> peers = harness->startSession(1);
    const std::uint32_t client = peers[1].getLocalPlayer();
    peers.pop_back();

    const std::vector<Received> server = harness->waitFor(peers[0], 1);
    ASSERT_EQ(server.size(), 1U);
    EXPECT_EQ(server[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(server[0].player, client);
}

// An app that leaves the match as it hears an event lets go of its peer right there, which then hands it nothing more.
TEST_P(PeerContractTest, HandsNothingMoreOnceTheAppLetsGoOfThePeerAsItHearsAnEvent) {
    std::vector<Peer> peers = harness->startSession(1);
    for (int index = 0; index < 5; ++index) {
        peers[0].send(peers[1].getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(std::to_string(index)));
    }

    for (int index = 0; index < PeerHarness::kSettleSteps; ++index) {
        harness->step();
    }

    // A peer that simulates a slow network takes what arrived with the first call and hands it over some steps later.
    int heard = 0;
    for (int index = 0; index < PeerHarness::kMaxSteps && heard == 0; ++index) {
        // clang-format off
        peers[1].receive([&](const Peer::Event&) {
            ++heard;
            peers[1] = Peer(PeerClient());
        });
        // clang-format on
        harness->step();
    }

    EXPECT_EQ(heard, 1);
}

TEST_P(PeerContractTest, CountsTheBytesOfEachConnection) {
    const std::vector<Peer> peers = harness->startSession(1);
    const std::uint32_t server = peers[0].getLocalPlayer();
    const std::uint32_t client = peers[1].getLocalPlayer();
    for (int index = 0; index < 10; ++index) {
        peers[1].send(server, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Twelve bytes"));
    }

    static_cast<void>(harness->waitFor(peers[0], 10));
    const Peer::Stats sent = peers[1].getStats(server);
    const Peer::Stats received = peers[0].getStats(client);
    EXPECT_GE(sent.sentBytes, 120U);
    EXPECT_GE(received.receivedBytes, 120U);
    EXPECT_GE(sent.roundTrip, 0.0);
    EXPECT_GE(sent.loss, 0.0F);
    EXPECT_LE(sent.loss, 1.0F);
}

} // namespace haylen::net
