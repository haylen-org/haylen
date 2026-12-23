#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "net/PairedPeerConnections.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"

namespace haylen::net {

class WebRtcSessionTest : public ::testing::Test {
  public:
    // The sessions of players on one double of the connections of a platform, whose step first carries the signals of every session to the session of the player they name, as the server of an app would.
    class Harness final : public PeerMembersHarness {
      public:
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

            connections->step();
        }

      private:
        struct Signal {
            std::uint32_t from = 0;
            std::uint32_t to = 0;
            std::string text;
        };

        [[nodiscard]] Peer add(Peer::Role role, std::uint32_t player) {
            const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections->getClient(), {});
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
                    EXPECT_EQ(event.kind, WebRtcSession::EventKind::Signal) << event.text;
                    signals.push_back(Signal{.from = from, .to = event.player, .text = std::string(event.text)});
                });
                // clang-format on
            }

            return signals;
        }

        std::shared_ptr<PairedPeerConnections> connections = std::make_shared<PairedPeerConnections>();
        std::map<std::uint32_t, std::weak_ptr<WebRtcSession>> sessions;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

    [[nodiscard]] static std::unique_ptr<PeerMembersHarness> makeMembersHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // The events that the session handed the app.
    [[nodiscard]] static std::vector<std::pair<WebRtcSession::EventKind, std::string>> readEvents(WebRtcSession& session) {
        std::vector<std::pair<WebRtcSession::EventKind, std::string>> events;
        session.receive([&events](const WebRtcSession::Event& event) { events.emplace_back(event.kind, std::string(event.text)); });
        return events;
    }

    PairedPeerConnections connections;
};

INSTANTIATE_TEST_SUITE_P(WebRtcSession, PeerContractTest, ::testing::Values(&WebRtcSessionTest::makeHarness));
INSTANTIATE_TEST_SUITE_P(WebRtcSession, PeerMembersContractTest, ::testing::Values(&WebRtcSessionTest::makeMembersHarness));

TEST_F(WebRtcSessionTest, IsUnsupportedWhereThePlatformHasNoConnections) {
    try {
        static_cast<void>(WebRtcSession::create(platform::PeerConnectionsClient(), {}));
        FAIL() << "A session without the service of the platform was made.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_EQ(std::string_view(error.what()), platform::PeerConnectionsClient::kAbsent);
    }
}

TEST_F(WebRtcSessionTest, HandsThePlatformTheIceServersAsTheConfigurationOfTheBrowser) {
    const WebRtcSession::Options options{.iceServers = {{.urls = {"stun:stun.example.com"}}, {.urls = {"turn:turn.example.com"}, .username = "player", .credential = "secret"}}};
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), options);
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->connect(2);
    EXPECT_EQ(connections.getConfiguration(), R"({"iceServers":[{"urls":["stun:stun.example.com"]},{"credential":"secret","urls":["turn:turn.example.com"],"username":"player"}]})");

    const WebRtcSession::Options missing{.iceServers = {{.username = "player"}}};
    EXPECT_THROW(static_cast<void>(WebRtcSession::create(connections.getClient(), missing)), std::invalid_argument);
}

TEST_F(WebRtcSessionTest, HandsTheAppTheFailureOfAConnectionAndConnectsAgainAfterIt) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Client, 2);
    connections.refuseOffers();
    session->connect(1);
    connections.step();

    const std::vector<std::pair<WebRtcSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0].first, WebRtcSession::EventKind::Failed);
    EXPECT_EQ(events[0].second, "No way to the other player.");

    std::size_t peerEvents = 0;
    peer.receive([&peerEvents](const Peer::Event&) { ++peerEvents; });
    EXPECT_EQ(peerEvents, 0U);
    EXPECT_NO_THROW(session->connect(1));
}

TEST_F(WebRtcSessionTest, ConnectsAClientToItsServerAlone) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Client, 2);
    session->connect(1);
    EXPECT_THROW(session->connect(1), std::invalid_argument);
    EXPECT_THROW(session->connect(3), std::invalid_argument);
    EXPECT_THROW(session->signal(3, "offer 9"), std::invalid_argument);
    EXPECT_THROW(session->connect(2), std::invalid_argument);
}

} // namespace haylen::net
