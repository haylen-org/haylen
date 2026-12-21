#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>

#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchClock.hpp"
#include "haylen/net/Peer.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::net {

class MatchClockTest : public ::testing::Test {
  protected:
    // The authority of a match on a server and a player on a client of a simulated network, whose clocks advance by the same frames of uneven length.
    struct Match {
        MatchClock authority;
        MatchClock player;
        std::shared_ptr<LocalNetwork> network;
        Peer server;
        Peer client;
    };

    static Match makeMatch(const MatchClock::Options& player, const LocalNetwork::Options& network) {
        std::shared_ptr<LocalNetwork> created = LocalNetwork::create(network);
        Peer server = created->addPeer(Peer::Role::Server);
        Peer client = created->addPeer(Peer::Role::Client);
        return {.authority = MatchClock(), .player = MatchClock(player), .network = std::move(created), .server = std::move(server), .client = std::move(client)};
    }

    // Plays frames that alternate around 60 per second, and the player pings the authority every sixth frame, which answers with its precise step.
    static void play(Match& match, int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            const double seconds = (frame % 2 == 0) ? 0.0127 : 0.0207;
            static_cast<void>(match.authority.advance(seconds));
            static_cast<void>(match.player.advance(seconds));
            match.network->advance(seconds);
            if (frame % 6 == 0) {
                const std::array<double, 1> ping{match.player.getTime()};
                match.client.send(match.server.getLocalPlayer(), Peer::Channel::Unreliable, std::as_bytes(std::span(ping)));
            }

            answerPings(match);
            readAnswers(match);
        }
    }

    static void answerPings(Match& match) {
        // clang-format off
        match.server.receive([&match](const Peer::Event& event) {
            if (event.kind != Peer::EventKind::Received) {
                return;
            }

            const std::array<double, 2> answer{read(event.data, 0), match.authority.getPreciseStep()};
            match.server.send(event.player, Peer::Channel::Unreliable, std::as_bytes(std::span(answer)));
        });
        // clang-format on
    }

    static void readAnswers(Match& match) {
        // clang-format off
        match.client.receive([&match](const Peer::Event& event) {
            if (event.kind == Peer::EventKind::Received) {
                match.player.addSample(read(event.data, 0), read(event.data, 1));
            }
        });
        // clang-format on
    }

    static double read(std::span<const std::byte> data, std::size_t index) {
        std::array<std::byte, sizeof(double)> bytes{};
        std::ranges::copy(data.subspan(index * sizeof(double), sizeof(double)), bytes.begin());
        return std::bit_cast<double>(bytes);
    }
};

TEST_F(MatchClockTest, RunsTheStepsOfTheTimeThatPassedAndDropsWhatAFrameOwesBeyondItsMost) {
    MatchClock clock({.stepRate = 50.0, .maxSteps = 4});
    EXPECT_EQ(clock.advance(0.01), 0U);
    EXPECT_NEAR(clock.getAlpha(), 0.5, 1e-9);
    EXPECT_EQ(clock.advance(0.03), 2U);
    EXPECT_EQ(clock.getStep(), 2U);
    EXPECT_EQ(clock.advance(1.0), 4U);
    EXPECT_EQ(clock.getStep(), 6U);
    EXPECT_NEAR(clock.getTime(), 1.04, 1e-9);
    EXPECT_FALSE(clock.isSynced());
    EXPECT_DOUBLE_EQ(clock.getSpeed(), 1.0);
}

TEST_F(MatchClockTest, FollowsTheStepOfTheAuthorityOverANetworkWithLatencyAndJitter) {
    Match match = makeMatch({.minInputDelay = 1, .maxInputDelay = 12}, {.latency = 0.05, .jitter = 0.02, .seed = 7});
    play(match, 360);

    ASSERT_TRUE(match.player.isSynced());
    EXPECT_NEAR(match.player.getPreciseStep(), match.authority.getPreciseStep(), 1.0);
    EXPECT_EQ(match.player.getResyncCount(), 1U);
    EXPECT_GE(match.player.getSpeed(), 0.95);
    EXPECT_LE(match.player.getSpeed(), 1.05);
    EXPECT_GE(match.player.getRoundTrip(), 0.1);
    EXPECT_LE(match.player.getRoundTrip(), 0.2);

    // Half the round trip and twice the jitter, at 60 steps in a second.
    const auto expected = static_cast<std::uint32_t>(std::ceil(((match.player.getRoundTrip() * 0.5) + (2.0 * match.player.getJitter())) * 60.0));
    EXPECT_EQ(match.player.getInputDelay(), expected);
    EXPECT_GE(expected, 4U);
    EXPECT_EQ(match.player.getInputStep(), match.player.getStep() + expected);
}

TEST_F(MatchClockTest, RunsAheadOfTheAuthorityByItsLeadAndKeepsTheInputDelayWithinItsBounds) {
    Match match = makeMatch({.lead = 3.0, .minInputDelay = 2, .maxInputDelay = 2}, {.latency = 0.08, .jitter = 0.01, .seed = 3});
    play(match, 360);

    EXPECT_NEAR(match.player.getPreciseStep(), match.authority.getPreciseStep() + 3.0, 1.0);
    EXPECT_EQ(match.player.getInputDelay(), 2U);
}

TEST_F(MatchClockTest, ClosesASmallGapByItsSpeedAndMovesAtOnceBeyondTheDrift) {
    MatchClock clock({.stepRate = 60.0, .maxSpeedChange = 0.05, .settleTime = 1.0, .maxDrift = 0.5, .samples = 1});
    static_cast<void>(clock.advance(1.0));
    clock.addSample(1.0, 60.0);
    EXPECT_EQ(clock.getResyncCount(), 1U);
    EXPECT_EQ(clock.getStep(), 60U);

    // The authority answers 6 steps ahead of this clock, a gap that the speed closes.
    static_cast<void>(clock.advance(0.1));
    clock.addSample(1.1, 72.0);
    static_cast<void>(clock.advance(0.1));
    EXPECT_NEAR(clock.getSpeed(), 1.05, 1e-9);
    EXPECT_EQ(clock.getResyncCount(), 1U);

    // An answer 60 steps ahead is beyond the drift of half a second, so the clock moves to it.
    clock.addSample(1.2, 132.0);
    EXPECT_EQ(clock.advance(0.0), 0U);
    EXPECT_EQ(clock.getResyncCount(), 2U);
    EXPECT_EQ(clock.getStep(), 132U);
}

TEST_F(MatchClockTest, RefusesOptionsAndSamplesOutOfTheirRanges) {
    EXPECT_THROW(MatchClock({.stepRate = 0.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.maxSteps = 0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.maxSpeedChange = 1.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.maxDrift = 0.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.minInputDelay = 3, .maxInputDelay = 2}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.samples = 0}), std::invalid_argument);

    MatchClock clock;
    EXPECT_THROW(static_cast<void>(clock.advance(-1.0)), std::invalid_argument);
    static_cast<void>(clock.advance(1.0));
    EXPECT_THROW(clock.addSample(2.0, 10.0), std::invalid_argument);
    EXPECT_THROW(clock.addSample(0.5, NAN), std::invalid_argument);
    EXPECT_FALSE(clock.isSynced());
}

TEST_F(MatchClockTest, AdvancesAndTakesSamplesWithoutAllocatingOnceItsWindowIsFull) {
    MatchClock clock({.samples = 4});
    for (int sample = 0; sample < 4; ++sample) {
        static_cast<void>(clock.advance(0.05));
        clock.addSample(clock.getTime() - 0.04, clock.getPreciseStep());
    }

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 32; ++frame) {
        static_cast<void>(clock.advance(1.0 / 60.0));
        clock.addSample(clock.getTime() - 0.04, clock.getPreciseStep() + 1.2);
    }

    EXPECT_EQ(tracker.getAllocations(), 0U);
}

} // namespace haylen::net
