#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"
#include "net/webrtc/WebRtcConnections.hpp"

namespace haylen::net {

class WebRtcConnectionsTest : public ::testing::Test {
  public:
    // The sessions of players whose connections run over the sockets of this machine, whose step carries the signals of every session to the session of the player they name, as the server of an app does.
    class Harness final : public PeerMembersHarness {
      public:
        Harness() {
            connections.attach(jobs, process.getLifetime(), "Check the network of the app.");
        }

        // The process ends after its last engine closed the connections, which ends the threads that carried them.
        ~Harness() override {
            connections.detach();
            process.end();
        }

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "WebRtcSession";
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
            for (const Signal& signal : takeSignals()) {
                if (const std::shared_ptr<WebRtcSession> target = findSession(signal.to)) {
                    target->signal(signal.from, signal.text);
                }
            }

            pump();
        }

        // Lets the connections run for a step and report what they brought.
        void pump() {
            std::ignore = jobs.poll(kPollBudget);
            std::ignore = connections.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        [[nodiscard]] WebRtcConnections& getConnections() noexcept {
            return connections;
        }

      private:
        struct Signal {
            std::uint32_t from = 0;
            std::uint32_t to = 0;
            std::string text;
        };

        static constexpr std::chrono::milliseconds kPollBudget{5};

        [[nodiscard]] Peer add(Peer::Role role, std::uint32_t player) {
            const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {.localAddresses = true});
            sessions.emplace(player, session);
            return session->addPeer(role, player);
        }

        // A session lives while the test holds its peer.
        [[nodiscard]] std::shared_ptr<WebRtcSession> findSession(std::uint32_t player) const {
            const auto found = sessions.find(player);
            return found == sessions.end() ? nullptr : found->second.lock();
        }

        [[nodiscard]] std::vector<Signal> takeSignals() const {
            std::vector<Signal> signals;
            for (const auto& [player, held] : sessions) {
                const std::shared_ptr<WebRtcSession> session = held.lock();
                if (!session) {
                    continue;
                }

                // clang-format off
                session->receive([&signals, from = player](const WebRtcSession::Event& event) {
                    EXPECT_EQ(event.kind, WebRtcSession::EventKind::Signal) << event.message;
                    signals.push_back(Signal{.from = from, .to = event.player, .text = std::string(event.text)});
                });
                // clang-format on
            }

            return signals;
        }

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        core::LifetimeSource process;
        WebRtcConnections connections;
        std::map<std::uint32_t, std::weak_ptr<WebRtcSession>> sessions;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

    [[nodiscard]] static std::unique_ptr<PeerMembersHarness> makeMembersHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // Steps the connections until the session hands the app an event, and fails the test once the bound runs out.
    [[nodiscard]] std::pair<WebRtcSession::EventKind, std::string> waitForEvent(WebRtcSession& session) {
        std::pair<WebRtcSession::EventKind, std::string> seen{WebRtcSession::EventKind::Signal, {}};
        for (int index = 0; index < PeerHarness::kMaxSteps && !session.hasEvents(); ++index) {
            harness.pump();
        }

        EXPECT_TRUE(session.hasEvents());
        session.receive([&seen](const WebRtcSession::Event& event) { seen = {event.kind, std::string(event.message)}; });
        return seen;
    }

    Harness harness;
};

INSTANTIATE_TEST_SUITE_P(WebRtcSession, PeerContractTest, ::testing::Values(&WebRtcConnectionsTest::makeHarness));
INSTANTIATE_TEST_SUITE_P(WebRtcSession, PeerMembersContractTest, ::testing::Values(&WebRtcConnectionsTest::makeMembersHarness));

TEST_F(WebRtcConnectionsTest, NamesTheServerWhoseAddressItCannotRead) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(harness.getConnections().getClient(), {.iceServers = {{.urls = {"https://stun.example.com"}}}});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->connect(2);

    const auto [kind, text] = waitForEvent(*session);
    EXPECT_EQ(kind, WebRtcSession::EventKind::Failed);
    EXPECT_NE(text.find("cannot read \"https://stun.example.com\" as the address of a STUN or TURN server"), std::string::npos) << text;
}

TEST_F(WebRtcConnectionsTest, FailsTheConnectionOfASignalThatItCannotRead) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(harness.getConnections().getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->signal(2, R"({"attempt":7,"description":{"type":"offer"}})");

    const auto [kind, text] = waitForEvent(*session);
    EXPECT_EQ(kind, WebRtcSession::EventKind::Failed);
    EXPECT_NE(text.find("Hand the session every signal of that player once"), std::string::npos) << text;
}

TEST_F(WebRtcConnectionsTest, TellsTheEndOfAConnectionOnceWhenTheListenerOfItsFailureFails) {
    using Event = platform::PeerConnectionsClient::Event;
    using EventKind = platform::PeerConnectionsClient::EventKind;
    std::vector<EventKind> heard;
    // clang-format off
    const HaylenCallback listener = core::ContractCallback::make<Event>([&heard](const Event& event) {
        heard.push_back(event.kind);
        if (event.kind == EventKind::Failed) {
            throw std::runtime_error("The listener fails.");
        }
    });
    // clang-format on
    const platform::PeerConnectionClient connection = harness.getConnections().getClient().open("{}", listener);
    connection.signal(R"({"description":{"type":"offer"}})");
    int failures = 0;
    for (int index = 0; index < PeerHarness::kMaxSteps && failures == 0; ++index) {
        try {
            harness.pump();
        } catch (const std::runtime_error&) {
            ++failures;
        }
    }

    harness.pump();
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(heard, (std::vector<EventKind>{EventKind::Failed, EventKind::Closed}));
    connection.release();
}

} // namespace haylen::net
