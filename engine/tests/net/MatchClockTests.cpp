#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchClock.hpp"
#include "haylen/net/Peer.hpp"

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

    // The frames of a machine: most take the usual time, and a share of them, in percent, takes the long one.
    struct Frames {
        double usual = 1.0 / 60.0;
        double longest = 1.0 / 60.0;
        std::uint32_t longShare = 0;
    };

    // A player that runs its steps ahead of a server and sends the command of each one, on a machine with frames of its own. The server tells the player how early its commands arrive and counts the steps that it ran without one.
    class CommandMatch final {
      public:
        explicit CommandMatch(Frames ofPlayer) : playerFrames(ofPlayer) {}

        // Plays the seconds of a match and answers the share of the steps after the first seconds that ran without their command.
        double play(double seconds) {
            double nextPlayer = 0.0;
            double nextServer = 0.0;
            for (now = 0.0; now < seconds; now += kTick) {
                network->advance(kTick);
                if (now >= nextServer) {
                    updateServer(now - serverTime);
                    serverTime = now;
                    nextServer = now + kServerFrame;
                }

                if (now >= nextPlayer) {
                    updatePlayer(now - playerTime);
                    playerTime = now;
                    nextPlayer = now + takeFrame();
                }
            }

            return static_cast<double>(lateSteps) / static_cast<double>(countedSteps);
        }

        [[nodiscard]] double getMeanLead() const noexcept {
            return leads / static_cast<double>(countedSteps);
        }

      private:
        enum class Kind : std::uint8_t { Clock, Commands, Arrival };

        using Message = std::array<double, 3>;

        static constexpr double kTick = 1.0 / 480.0;
        static constexpr double kServerFrame = 1.0 / 60.0;
        static constexpr double kWarmUp = 8.0;
        static constexpr std::uint64_t kMargin = 2;
        static constexpr std::uint64_t kRepeated = 9;

        double takeFrame() {
            return random() % 100 < playerFrames.longShare ? playerFrames.longest : playerFrames.usual;
        }

        void updatePlayer(double seconds) {
            // clang-format off
            client.receive([this](const Peer::Event& event) {
                if (event.kind == Peer::EventKind::Received && read(event.data, 0) == static_cast<double>(Kind::Clock)) {
                    player.addSample(read(event.data, 1), read(event.data, 2));
                } else if (event.kind == Peer::EventKind::Received) {
                    player.addArrival(static_cast<std::int64_t>(read(event.data, 1)));
                }
            });
            // clang-format on

            static_cast<void>(player.advance(seconds));
            if (player.getTime() >= nextPing) {
                nextPing = player.getTime() + 0.25;
                send(client, server.getLocalPlayer(), Kind::Clock, player.getTime(), 0.0);
            }

            const std::uint64_t target = player.getInputStep() + kMargin;
            if (player.isSynced() && target > sentStep) {
                sentStep = target;
                send(client, server.getLocalPlayer(), Kind::Commands, static_cast<double>(target), 0.0);
            }
        }

        void updateServer(double seconds) {
            // clang-format off
            server.receive([this](const Peer::Event& event) {
                if (event.kind == Peer::EventKind::Received && read(event.data, 0) == static_cast<double>(Kind::Clock)) {
                    send(server, event.player, Kind::Clock, read(event.data, 1), authority.getPreciseStep());
                } else if (event.kind == Peer::EventKind::Received) {
                    takeCommands(event.player, static_cast<std::uint64_t>(read(event.data, 1)));
                }
            });
            // clang-format on

            const std::uint32_t steps = authority.advance(seconds);
            for (std::uint32_t index = 0; index < steps; ++index) {
                runStep(authority.getStep() - steps + index + 1);
            }
        }

        // A packet holds the commands up to its last step and repeats the ones before it, so the oldest new one tells how early the player is.
        void takeCommands(std::uint32_t from, std::uint64_t last) {
            if (last <= heardStep) {
                return;
            }

            const std::uint64_t first = last - std::min(last - 1, kRepeated);
            const std::uint64_t oldest = heardStep == 0 ? last : std::max(first, heardStep + 1);
            send(server, from, Kind::Arrival, static_cast<double>(oldest) - 1.0 - static_cast<double>(authority.getStep()), 0.0);
            for (std::uint64_t step = oldest; step <= last; ++step) {
                commands.insert(step);
            }
            heardStep = last;
        }

        void runStep(std::uint64_t step) {
            const bool commanded = commands.erase(step) > 0;
            if (now >= kWarmUp) {
                ++countedSteps;
                lateSteps += commanded ? 0 : 1;
                leads += static_cast<double>(sentStep) - static_cast<double>(step);
            }
        }

        static void send(Peer& from, std::uint32_t to, Kind kind, double first, double second) {
            const Message message{static_cast<double>(kind), first, second};
            from.send(to, Peer::Channel::Unreliable, std::as_bytes(std::span(message)));
        }

        Frames playerFrames;
        std::mt19937 random{3};
        MatchClock authority;
        MatchClock player{{.minInputDelay = 1, .maxInputDelay = 40}};
        std::shared_ptr<LocalNetwork> network = LocalNetwork::create({.latency = 0.01, .jitter = 0.015, .seed = 4});
        Peer server = network->addPeer(Peer::Role::Server);
        Peer client = network->addPeer(Peer::Role::Client);
        std::set<std::uint64_t> commands;
        double now = 0.0;
        double playerTime = 0.0;
        double serverTime = 0.0;
        double nextPing = 0.0;
        double leads = 0.0;
        std::uint64_t sentStep = 0;
        std::uint64_t heardStep = 0;
        std::uint64_t countedSteps = 0;
        std::uint64_t lateSteps = 0;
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
    EXPECT_NEAR(static_cast<double>(match.player.getInputStep()), match.authority.getPreciseStep() + expected, 2.0);
}

// The state of a step leaves the server once in each of its frames, and the player shows it only once the next one arrived too, on a good line and on a bad one.
TEST_F(MatchClockTest, ShowsAStateWhoseNextOneArrivedWhateverTheNetworkIs) {
    for (const LocalNetwork::Options& network : {LocalNetwork::Options{.latency = 0.01, .seed = 5}, LocalNetwork::Options{.latency = 0.05, .jitter = 0.02, .seed = 5}, LocalNetwork::Options{.latency = 0.12, .jitter = 0.04, .loss = 0.03F, .seed = 5}}) {
        Match match = makeMatch({.lead = 2.0}, network);
        const std::shared_ptr<LocalNetwork> states = LocalNetwork::create(network);
        const Peer server = states->addPeer(Peer::Role::Server);
        const Peer client = states->addPeer(Peer::Role::Client);
        double newest = 0.0;
        double shown = 0.0;
        int early = 0;
        constexpr int kWarmUp = 300;
        constexpr int kFrames = 1500;
        for (int frame = 0; frame < kWarmUp + kFrames; ++frame) {
            play(match, 1);
            states->advance(1.0 / 60.0);
            // clang-format off
            client.receive([&newest](const Peer::Event& event) {
                if (event.kind == Peer::EventKind::Received) {
                    newest = std::max(newest, read(event.data, 0));
                }
            });
            // clang-format on
            if (frame > 60) {
                EXPECT_GE(match.player.getViewStep(), shown);
            }

            shown = match.player.getViewStep();
            early += frame >= kWarmUp && std::ceil(shown) > newest ? 1 : 0;
            const std::array<double, 1> state{static_cast<double>(match.authority.getStep())};
            if (frame > 60) {
                server.send(client.getLocalPlayer(), Peer::Channel::Unreliable, std::as_bytes(std::span(state)));
            }
        }

        EXPECT_LT(early, kFrames / 20) << "A latency of " << network.latency << " seconds.";
        EXPECT_LT(match.player.getViewDelay(), (network.latency + (2.0 * network.jitter)) * 60.0 + 6.0);
    }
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

// A server that falls behind drops the steps that it missed, so the best sample from before names steps that the server only reaches later, and the commands of the player would come so early that the server refuses them. Two answers tell the player, while one late answer alone tells nothing.
TEST_F(MatchClockTest, FollowsAnAuthorityThatLostTimeWithinAFewSamples) {
    MatchClock clock({.maxSteps = 60, .minInputDelay = 0, .maxInputDelay = 0, .samples = 16});
    // clang-format off
    const auto hear = [&clock](double roundTrip, double lost) {
        static_cast<void>(clock.advance(0.25));
        clock.addSample(clock.getTime() - roundTrip, ((clock.getTime() - (roundTrip * 0.5)) * 60.0) - lost);
        return (clock.getTime() * 60.0) - static_cast<double>(clock.getInputStep());
    };
    // clang-format on

    hear(0.02, 0.0);
    for (int answer = 0; answer < 8; ++answer) {
        EXPECT_NEAR(hear(0.06, 0.0), 0.0, 1.0);
    }

    EXPECT_NEAR(hear(0.06, 30.0), 0.0, 1.0);
    EXPECT_NEAR(hear(0.06, 0.0), 0.0, 1.0);
    EXPECT_NEAR(hear(0.06, 40.0), 0.0, 1.0);

    // The clock runs slower from the next frame on until it stands where the server is.
    for (int answer = 0; answer < 60; ++answer) {
        static_cast<void>(hear(0.06, 40.0));
    }

    EXPECT_NEAR(hear(0.06, 40.0), 40.0, 2.0);
}

// A player whose server stood still sends its commands early by the whole pause, so the match feels dead until the clock is back. The change that nobody sees would take 20 seconds for a pause of one.
TEST_F(MatchClockTest, ComesBackInStepSoonAfterItsServerStoodStill) {
    constexpr double kFrame = 1.0 / 60.0;
    constexpr double kRoundTrip = 0.05;
    MatchClock server;
    MatchClock player;
    int frame = 0;
    // clang-format off
    const auto play = [&](int frames, bool running) {
        for (int count = 0; count < frames; ++count) {
            static_cast<void>(player.advance(kFrame));
            if (running) {
                static_cast<void>(server.advance(kFrame));
            }

            if (++frame % 15 == 0 && running) {
                player.addSample(player.getTime() - kRoundTrip, server.getPreciseStep() - (kRoundTrip * 0.5 * server.getStepRate()));
            }
        }
    };
    // clang-format on

    play(240, true);
    ASSERT_NEAR(player.getPreciseStep(), server.getPreciseStep(), 1.0);
    play(60, false);
    play(30, true);
    EXPECT_GT(player.getPreciseStep(), server.getPreciseStep() + 50.0);
    play(150, true);
    EXPECT_NEAR(player.getPreciseStep(), server.getPreciseStep(), 4.0);
    EXPECT_EQ(player.getResyncCount(), 1U);

    // The small gap that is left closes as slowly as any drift.
    EXPECT_GE(player.getSpeed(), 0.95);
}

// The pings of a pause come back all at once and late, one after the whole pause. A delay that covered them would hold back the input of the player for seconds after a pause that is over, while a network that turned slow keeps raising the delay.
TEST_F(MatchClockTest, KeepsTheInputDelayOfTheNetworkAfterItsServerStoodStill) {
    MatchClock clock({.maxSteps = 60, .minInputDelay = 0, .maxInputDelay = 60, .samples = 16});
    // clang-format off
    const auto hear = [&clock](double roundTrip) {
        clock.addSample(clock.getTime() - roundTrip, (clock.getTime() - (roundTrip * 0.5)) * 60.0);
    };
    // clang-format on

    static_cast<void>(clock.advance(1.0));
    for (int answer = 0; answer < 16; ++answer) {
        static_cast<void>(clock.advance(0.25));
        hear(0.09);
    }

    ASSERT_EQ(clock.getInputDelay(), 3U);
    static_cast<void>(clock.advance(1.0));
    for (const double roundTrip : {1.09, 0.84, 0.59, 0.34}) {
        hear(roundTrip);
    }

    EXPECT_EQ(clock.getInputDelay(), 3U);
    EXPECT_NEAR(clock.getRoundTrip(), 0.09, 1.0e-6);

    for (int answer = 0; answer < 16; ++answer) {
        static_cast<void>(clock.advance(0.25));
        hear(0.39);
    }

    EXPECT_EQ(clock.getInputDelay(), 12U);
}

TEST_F(MatchClockTest, NamesTheStepOfTheAuthorityForTheInputAfterAFrameThatDroppedSteps) {
    MatchClock clock({.maxSteps = 8, .minInputDelay = 2, .maxInputDelay = 2, .samples = 1});
    static_cast<void>(clock.advance(1.0));
    clock.addSample(1.0, 60.0);
    EXPECT_EQ(clock.getInputStep(), 62U);

    // The authority ran 30 steps meanwhile, while the frame runs 8 and the clock closes the rest by its speed.
    EXPECT_EQ(clock.advance(0.5), 8U);
    EXPECT_EQ(clock.getStep(), 68U);
    EXPECT_EQ(clock.getInputStep(), 92U);
}

TEST_F(MatchClockTest, RaisesTheInputDelayByALateCommandAtOnceAndGivesItBackSlowly) {
    MatchClock clock({.minInputDelay = 1, .maxInputDelay = 7, .maxInputRise = 4, .calmTime = 5.0, .samples = 1});
    clock.addArrival(-3);
    EXPECT_EQ(clock.getInputRise(), 0U);
    static_cast<void>(clock.advance(1.0));
    clock.addSample(1.0, 60.0);

    // Later commands left before the raise, so they change nothing until the next ones can have arrived.
    clock.addArrival(-3);
    clock.addArrival(-3);
    EXPECT_EQ(clock.getInputDelay(), 4U);
    static_cast<void>(clock.advance(0.2));
    clock.addArrival(-100);
    EXPECT_EQ(clock.getInputDelay(), 7U);
    EXPECT_EQ(clock.getInputRise(), 6U);

    static_cast<void>(clock.advance(4.9));
    clock.addArrival(2);
    EXPECT_EQ(clock.getInputRise(), 6U);
    static_cast<void>(clock.advance(0.2));
    clock.addArrival(0);
    clock.addArrival(2);
    EXPECT_EQ(clock.getInputRise(), 5U);

    // After the first step one more comes back in each half second, while the smallest margin leaves room for it.
    static_cast<void>(clock.advance(0.4));
    clock.addArrival(2);
    EXPECT_EQ(clock.getInputRise(), 5U);
    static_cast<void>(clock.advance(0.2));
    clock.addArrival(3);
    EXPECT_EQ(clock.getInputRise(), 4U);
    static_cast<void>(clock.advance(0.6));
    clock.addArrival(3);
    EXPECT_EQ(clock.getInputRise(), 3U);

    // Without room, or after a late command, the calm time starts again.
    static_cast<void>(clock.advance(0.3));
    clock.addArrival(1);
    static_cast<void>(clock.advance(0.3));
    clock.addArrival(5);
    static_cast<void>(clock.advance(0.6));
    clock.addArrival(5);
    EXPECT_EQ(clock.getInputRise(), 3U);
    static_cast<void>(clock.advance(4.5));
    clock.addArrival(5);
    EXPECT_EQ(clock.getInputRise(), 2U);
    clock.addArrival(-1);
    static_cast<void>(clock.advance(0.6));
    clock.addArrival(5);
    EXPECT_EQ(clock.getInputRise(), 3U);
}

TEST_F(MatchClockTest, BringsTheCommandsOfSlowAndUnevenFramesInTime) {
    struct Case {
        const char* name;
        Frames frames;
        double lateShare;
        double lead;
    };

    // A machine that stands still for a quarter of a second in every twentieth frame loses the commands of the time it stood, which no delay brings back.
    const std::array<Case, 5> cases{{
        {.name = "60 frames in a second", .frames = {}, .lateShare = 0.001, .lead = 4.0},
        {.name = "15 frames in a second", .frames = {.usual = 1.0 / 15.0}, .lateShare = 0.01, .lead = 6.0},
        {.name = "10 frames in a second", .frames = {.usual = 1.0 / 10.0}, .lateShare = 0.01, .lead = 8.0},
        {.name = "frames of a tenth of a second now and then", .frames = {.longest = 0.1, .longShare = 5}, .lateShare = 0.01, .lead = 9.0},
        {.name = "frames of a quarter of a second now and then", .frames = {.longest = 0.25, .longShare = 5}, .lateShare = 0.2, .lead = 12.0},
    }};
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.name);
        CommandMatch match(entry.frames);
        EXPECT_LE(match.play(48.0), entry.lateShare);
        EXPECT_LE(match.getMeanLead(), entry.lead);
    }
}

TEST_F(MatchClockTest, RefusesOptionsAndSamplesOutOfTheirRanges) {
    EXPECT_THROW(MatchClock({.stepRate = 0.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.maxSteps = 0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.maxSpeedChange = 1.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.maxDrift = 0.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.minInputDelay = 3, .maxInputDelay = 2}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.calmTime = 0.0}), std::invalid_argument);
    EXPECT_THROW(MatchClock({.samples = 0}), std::invalid_argument);

    MatchClock clock;
    EXPECT_THROW(static_cast<void>(clock.advance(-1.0)), std::invalid_argument);
    static_cast<void>(clock.advance(1.0));
    EXPECT_THROW(clock.addSample(2.0, 10.0), std::invalid_argument);
    EXPECT_THROW(clock.addSample(0.5, NAN), std::invalid_argument);
    EXPECT_THROW(clock.addSample(0.5, 1e300), std::invalid_argument);
    EXPECT_FALSE(clock.isSynced());
}

} // namespace haylen::net
