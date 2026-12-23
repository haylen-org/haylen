#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/test/FakePlatformPeerConnection.hpp"
#include "haylen/test/FakePlatformPeerConnections.hpp"

namespace haylen::net {

// The rules of a session over the fakes of a platform, while the tests of the connections of the engine run its peers over real ones.
class WebRtcSessionTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        connections.answers.open = [this](std::string_view value, HaylenCallback events) {
            configuration = value;
            listener = std::make_unique<core::ContractCallback>(events);
            return connection.getClient();
        };
        // clang-format on
    }

    // Tells the session an event of its connection, as the platform does.
    void report(platform::PeerConnectionsClient::EventKind kind, std::string_view text = {}) const {
        const HaylenPlatformPeerConnectionsEvent event = platform::PeerConnectionsClient::Event::toC({.kind = kind, .text = text});
        listener->invoke(event.header);
    }

    // The events that the session handed the app.
    [[nodiscard]] static std::vector<std::pair<WebRtcSession::EventKind, std::string>> readEvents(WebRtcSession& session) {
        std::vector<std::pair<WebRtcSession::EventKind, std::string>> events;
        session.receive([&events](const WebRtcSession::Event& event) { events.emplace_back(event.kind, std::string(event.text)); });
        return events;
    }

    test::FakePlatformPeerConnection connection;
    test::FakePlatformPeerConnections connections;
    std::unique_ptr<core::ContractCallback> listener;
    std::string configuration;
};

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
    EXPECT_EQ(configuration, R"({"iceServers":[{"urls":["stun:stun.example.com"]},{"credential":"secret","urls":["turn:turn.example.com"],"username":"player"}]})");

    const WebRtcSession::Options missing{.iceServers = {{.username = "player"}}};
    EXPECT_THROW(static_cast<void>(WebRtcSession::create(connections.getClient(), missing)), std::invalid_argument);
}

TEST_F(WebRtcSessionTest, HandsTheAppTheFailureOfAConnectionAndConnectsAgainAfterIt) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Client, 2);
    session->connect(1);
    report(platform::PeerConnectionsClient::EventKind::Failed, "No way to the other player.");
    report(platform::PeerConnectionsClient::EventKind::Closed);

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
