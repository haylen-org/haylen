#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/UdpSession.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"

namespace haylen::net {

class DirectSessionTest : public ::testing::Test {
  public:
    // The sessions of players on UDP sockets of this machine, which learn their addresses from a `UdpSession` server, all on the event loop of one job system. Each step carries the signals of every session to the session of the player they name, as the server of an app would, and updates the sessions with the time of a steady clock.
    class Harness final : public PeerMembersHarness {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "DirectSession";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(add(Peer::Role::Server, 1));
            for (std::uint32_t player = 2; player < clients + 2; ++player) {
                peers.push_back(add(Peer::Role::Client, player));
                findSession(player)->connect(1);
            }

            return peers;
        }

        [[nodiscard]] std::vector<Peer> startMembers(std::size_t count) override {
            std::vector<Peer> peers;
            for (std::uint32_t player = 1; player <= count; ++player) {
                peers.push_back(add(Peer::Role::Member, player));
                for (std::uint32_t other = 1; other < player; ++other) {
                    findSession(player)->connect(other);
                }
            }

            return peers;
        }

        void step() override {
            std::ignore = jobs.poll(kPollBudget);
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            stun->update(now);
            for (const Signal& signal : takeSignals()) {
                if (const std::shared_ptr<DirectSession> target = findSession(signal.to)) {
                    target->signal(signal.from, signal.text);
                }
            }

            for (const auto& [player, held] : sessions) {
                if (const std::shared_ptr<DirectSession> session = held.lock()) {
                    session->update(now);
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

      private:
        static constexpr std::chrono::milliseconds kPollBudget{5};

        struct Signal {
            std::uint32_t from = 0;
            std::uint32_t to = 0;
            std::string text;
        };

        // The STUN server starts with the first player, once its socket bound its port.
        void startStun() {
            stun = UdpSession::create(jobs, {.role = Peer::Role::Server, .host = "127.0.0.1", .maxHandshakesPerSecond = 1000.0});
            stunPeer = std::make_unique<Peer>(stun->addPeer());
            for (int index = 0; index < kMaxSteps && stun->getPort() == 0; ++index) {
                step();
            }

            ASSERT_GT(stun->getPort(), 0);
        }

        [[nodiscard]] Peer add(Peer::Role role, std::uint32_t player) {
            if (!stun) {
                startStun();
            }

            const std::shared_ptr<DirectSession> session = DirectSession::create(jobs, {.iceServers = {{.urls = {"stun:127.0.0.1:" + std::to_string(stun->getPort())}}}});
            sessions.emplace(player, session);
            return session->addPeer(role, player);
        }

        // A session lives while the test holds its peer.
        [[nodiscard]] std::shared_ptr<DirectSession> findSession(std::uint32_t player) const {
            const auto found = sessions.find(player);
            return found == sessions.end() ? nullptr : found->second.lock();
        }

        [[nodiscard]] std::vector<Signal> takeSignals() const {
            std::vector<Signal> signals;
            for (const auto& [player, held] : sessions) {
                const std::shared_ptr<DirectSession> session = held.lock();
                if (!session) {
                    continue;
                }

                // clang-format off
                session->receive([&signals, from = player](const DirectSession::Event& event) {
                    EXPECT_EQ(event.kind, DirectSession::EventKind::Signal) << event.message;
                    signals.push_back(Signal{.from = from, .to = event.player, .text = std::string(event.text)});
                });
                // clang-format on
            }

            return signals;
        }

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        std::shared_ptr<UdpSession> stun;
        std::unique_ptr<Peer> stunPeer;
        std::map<std::uint32_t, std::weak_ptr<DirectSession>> sessions;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

    [[nodiscard]] static std::unique_ptr<PeerMembersHarness> makeMembersHarness() {
        return std::make_unique<Harness>();
    }
};

INSTANTIATE_TEST_SUITE_P(DirectSession, PeerContractTest, ::testing::Values(&DirectSessionTest::makeHarness));
INSTANTIATE_TEST_SUITE_P(DirectSession, PeerMembersContractTest, ::testing::Values(&DirectSessionTest::makeMembersHarness));

} // namespace haylen::net
