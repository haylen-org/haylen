#include <gtest/gtest.h>

#include <array>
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

TEST_F(WebRtcSessionTest, KeepsToTheNetworkOfEachPlayerWithoutTheLocalAddresses) {
    std::vector<std::string> taken;
    connection.answers.signal = [&taken](std::string_view text) { taken.emplace_back(text); };
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {.localAddresses = false});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->connect(2);

    struct Case {
        std::string_view signal;
        std::string_view told;
        std::string_view taken;
    };

    constexpr std::string_view kNone;
    constexpr std::array<Case, 6> kCases{{
        {R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 192.168.1.20 4000 typ host"}})", kNone, kNone},
        {R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 2001:db8::20 4000 typ host"}})", kNone, R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 2001:db8::20 4000 typ host"}})"},
        {R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 router.home 4000 typ srflx"}})", R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 router.home 4000 typ srflx"}})", kNone},
        {R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 1f4712db-ea17-4bcf-a596-105139dfd8bf.local 4000 typ host"}})", R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 1f4712db-ea17-4bcf-a596-105139dfd8bf.local 4000 typ host"}})", R"({"candidate":{"candidate":"candidate:1 1 UDP 2122317823 1f4712db-ea17-4bcf-a596-105139dfd8bf.local 4000 typ host"}})"},
        {R"({"candidate":{"candidate":"candidate:2 1 UDP 1686109951 203.0.113.7 4000 typ srflx raddr 192.168.1.20 rport 4000"}})", R"({"candidate":{"candidate":"candidate:2 1 UDP 1686109951 203.0.113.7 4000 typ srflx raddr 0.0.0.0 rport 0"}})", R"({"candidate":{"candidate":"candidate:2 1 UDP 1686109951 203.0.113.7 4000 typ srflx raddr 192.168.1.20 rport 4000"}})"},
        {R"({"description":{"sdp":"v=0\r\na=candidate:1 1 UDP 1 10.0.0.2 4000 typ host\r\na=mid:0\r\n","type":"offer"}})", R"({"description":{"sdp":"v=0\r\na=mid:0\r\n","type":"offer"}})", R"({"description":{"sdp":"v=0\r\na=mid:0\r\n","type":"offer"}})"},
    }};

    for (const Case& item : kCases) {
        SCOPED_TRACE(item.signal);
        taken.clear();
        report(platform::PeerConnectionsClient::EventKind::Signal, item.signal);
        const std::vector<std::pair<WebRtcSession::EventKind, std::string>> told = readEvents(*session);
        ASSERT_EQ(told.size(), item.told.empty() ? 0U : 1U);
        EXPECT_EQ(told.empty() ? kNone : std::string_view(told.front().second), item.told);

        session->signal(2, item.signal);
        ASSERT_EQ(taken.size(), item.taken.empty() ? 0U : 1U);
        EXPECT_EQ(taken.empty() ? kNone : std::string_view(taken.front()), item.taken);
    }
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
