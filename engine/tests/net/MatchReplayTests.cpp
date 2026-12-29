#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchReplay.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/test/FakeNetPeer.hpp"
#include "net/PeerHarness.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

// Records the server of a match between two peers and plays the recording.
class MatchReplayTest : public ::testing::Test {
  protected:
    // An event with the time that the peer heard it.
    using Heard = std::tuple<double, Peer::EventKind, std::string>;

    void step(double seconds) {
        network->advance(seconds);
        watch->update(watch->getTime() + seconds);
    }

    void hear() {
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(peers[0], events);
    }

    static void send(const Peer& from, const Peer& to, std::string_view text) {
        from.send(to.getLocalPlayer(), Peer::Channel::Unreliable, PeerHarness::bytesOf(text));
    }

    // Plays a match in which the client says a word in each of its steps and the server answers, and then leaves.
    void play(std::size_t maxBytes = PeerWatch::kMaxRecording) {
        peers.push_back(watch->watch(network->addPeer(Peer::Role::Server)));
        watch->startRecording(peers[0].getClient(), maxBytes, [this](std::uint32_t, std::vector<std::byte> bytes) { ended = std::move(bytes); });
        peers.push_back(network->addPeer(Peer::Role::Client));
        for (const std::string_view word : {"One", "Two"}) {
            step(0.5);
            hear();
            send(peers[1], peers[0], word);
            send(peers[0], peers[1], "Yes");
        }

        step(0.5);
        hear();
        peers.pop_back();
        step(0.5);
        hear();
        step(0.25);
    }

    [[nodiscard]] static std::vector<Heard> listen(MatchReplay& replay, const Peer& peer, double seconds) {
        std::vector<Heard> heard;
        while (!replay.isFinished()) {
            replay.advance(seconds);
            std::vector<PeerHarness::Received> events;
            PeerHarness::take(peer, events);
            for (const PeerHarness::Received& event : events) {
                heard.emplace_back(replay.getTime(), event.kind, event.data);
            }
        }

        return heard;
    }

    [[nodiscard]] static std::string refusalOf(std::vector<std::byte> bytes) {
        return test::ContractFailure::codeOf([&bytes] { static_cast<void>(MatchReplay::create(std::move(bytes))); });
    }

    std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    std::shared_ptr<PeerWatch> watch = PeerWatch::create();
    std::vector<Peer> peers;
    std::vector<std::byte> ended;
};

TEST_F(MatchReplayTest, PlaysWhatThePeerHeardAndSentAtTheSameTimes) {
    play();
    const std::shared_ptr<MatchReplay> replay = MatchReplay::create(watch->stopRecording(peers[0].getClient()));
    EXPECT_NEAR(replay->getDuration(), 2.25, 0.0001);

    const Peer peer = replay->addPeer();
    EXPECT_EQ(peer.getLocalPlayer(), peers[0].getLocalPlayer());
    EXPECT_EQ(peer.getRole(), Peer::Role::Server);
    const std::vector<Heard> expected{{0.5, Peer::EventKind::Joined, ""}, {1.0, Peer::EventKind::Received, "One"}, {1.5, Peer::EventKind::Received, "Two"}, {2.0, Peer::EventKind::Left, ""}};
    EXPECT_EQ(listen(*replay, peer, 0.25), expected);

    std::vector<std::string> sent;
    replay->receiveSent([&sent](const MatchReplay::Sent& message) { sent.emplace_back(reinterpret_cast<const char*>(message.data.data()), message.data.size()); });
    EXPECT_EQ(sent, (std::vector<std::string>{"Yes", "Yes"}));
}

// A client that records from the start learns its ID only once it joined.
TEST_F(MatchReplayTest, PlaysAsThePlayerThatThePeerBecame) {
    test::FakeNetPeer transport;
    peers.push_back(watch->watch(Peer(transport.getClient())));
    watch->startRecording(peers[0].getClient());
    transport.answers.getLocalPlayer = [] { return 7U; };
    const std::shared_ptr<MatchReplay> replay = MatchReplay::create(watch->stopRecording(peers[0].getClient()));
    EXPECT_EQ(replay->addPeer().getLocalPlayer(), 7U);
    peers.clear();
}

TEST_F(MatchReplayTest, StartsAgainWithAnotherPeer) {
    play();
    const std::shared_ptr<MatchReplay> replay = MatchReplay::create(watch->stopRecording(peers[0].getClient()));
    std::vector<Peer> players;
    players.push_back(replay->addPeer());
    EXPECT_THROW(static_cast<void>(replay->addPeer()), std::logic_error);
    const std::vector<Heard> first = listen(*replay, players[0], 0.25);
    players.clear();
    EXPECT_THROW(replay->advance(0.25), std::logic_error);

    players.push_back(replay->addPeer());
    EXPECT_EQ(listen(*replay, players[0], 0.25), first);
}

TEST_F(MatchReplayTest, HandsOverTheRecordingOfAPeerThatLeft) {
    play();
    peers.clear();
    EXPECT_TRUE(ended.empty());
    step(0.0);
    EXPECT_NEAR(MatchReplay::create(ended)->getDuration(), 2.25, 0.0001);
}

TEST_F(MatchReplayTest, KeepsARecordingWithinItsBytes) {
    constexpr std::size_t kMost = 100;
    play(kMost);
    const std::vector<std::byte> bytes = watch->stopRecording(peers[0].getClient());
    EXPECT_LE(bytes.size(), kMost);
    const std::shared_ptr<MatchReplay> replay = MatchReplay::create(bytes);
    EXPECT_GT(replay->getDuration(), 0.0);
    EXPECT_LT(replay->getDuration(), 2.0);
}

TEST_F(MatchReplayTest, RefusesADamagedRecording) {
    play();
    const std::vector<std::byte> bytes = watch->stopRecording(peers[0].getClient());
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        EXPECT_EQ(refusalOf({bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)}), "badData") << size;
    }

    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    EXPECT_EQ(refusalOf(longer), "badData");

    std::vector<std::byte> newer = bytes;
    newer[4] = std::byte{200};
    EXPECT_EQ(refusalOf(newer), "versionMismatch");
}

} // namespace haylen::net
