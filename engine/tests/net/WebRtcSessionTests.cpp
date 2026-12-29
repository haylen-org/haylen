#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/test/FakePlatformPeerConnection.hpp"
#include "haylen/test/FakePlatformPeerConnections.hpp"
#include "net/PairedPeerConnections.hpp"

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
        const bool failed = kind == platform::PeerConnectionsClient::EventKind::Failed;
        const HaylenPlatformPeerConnectionsEvent event = platform::PeerConnectionsClient::Event::toC({.kind = kind, .code = "failed", .message = failed ? text : std::string_view(), .text = failed ? std::string_view() : text});
        listener->invoke(event.header);
    }

    // The events that the session handed the app.
    [[nodiscard]] static std::vector<std::pair<WebRtcSession::EventKind, std::string>> readEvents(WebRtcSession& session) {
        std::vector<std::pair<WebRtcSession::EventKind, std::string>> events;
        session.receive([&events](const WebRtcSession::Event& event) { events.emplace_back(event.kind, std::string(event.kind == WebRtcSession::EventKind::Signal ? event.text : event.message)); });
        return events;
    }

    // The text of a signal of the attempt.
    [[nodiscard]] static std::string writeSignal(std::string_view text, std::uint32_t attempt) {
        core::Json signal = core::Json::parse(text);
        signal["attempt"] = attempt;
        return signal.dump();
    }

    // Lets the connection signal an offer and returns the number of the attempt that the session tells with it.
    [[nodiscard]] std::uint32_t tellOffer(WebRtcSession& session) const {
        report(platform::PeerConnectionsClient::EventKind::Signal, kOffer);
        const std::vector<std::pair<WebRtcSession::EventKind, std::string>> told = readEvents(session);
        return told.size() == 1 ? core::Json::parse(told.front().second).at("attempt").get<std::uint32_t>() : 0;
    }

    static constexpr std::string_view kOffer = R"({"description":{"sdp":"v=0","type":"offer"}})";
    static constexpr std::string_view kAnswer = R"({"description":{"sdp":"v=0","type":"answer"}})";
    static constexpr std::string_view kCandidate = R"({"candidate":{"candidate":""}})";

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

// A friend who closes the laptop in the middle of a match leaves it once, so an app that connects again after a failure and after a player left does it once.
TEST_F(WebRtcSessionTest, TellsTheEndOfAnOpenConnectionOnlyAsThePlayerWhoLeaves) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->connect(2);
    report(platform::PeerConnectionsClient::EventKind::Opened);
    report(platform::PeerConnectionsClient::EventKind::Failed, "The other player is silent.");
    report(platform::PeerConnectionsClient::EventKind::Closed);

    EXPECT_TRUE(readEvents(*session).empty());
    std::vector<Peer::EventKind> kinds;
    peer.receive([&kinds](const Peer::Event& event) { kinds.push_back(event.kind); });
    EXPECT_EQ(kinds, (std::vector<Peer::EventKind>{Peer::EventKind::Joined, Peer::EventKind::Left}));
    EXPECT_NO_THROW(session->connect(2));
}

// A player who closed the game never answers, and an app that hears of it may try again or give up.
TEST_F(WebRtcSessionTest, FailsAConnectionThatNobodyAnswersOnce) {
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {.signalTimeout = 2.0});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    std::vector<Failure::Code> codes;
    const auto read = [&codes](const WebRtcSession::Event& event) { codes.push_back(event.code); };
    session->connect(2);
    session->update(10.0);
    session->update(12.0);
    session->receive(read);
    EXPECT_TRUE(codes.empty());

    session->update(12.1);
    session->update(20.0);
    session->receive(read);
    EXPECT_EQ(codes, std::vector<Failure::Code>{Failure::Code::Timeout});

    // A connection that failed by itself tells no second failure while it closes.
    session->connect(2);
    session->update(30.0);
    report(platform::PeerConnectionsClient::EventKind::Failed, "No way to the other player.");
    session->update(60.0);
    session->receive(read);
    EXPECT_EQ(codes, (std::vector<Failure::Code>{Failure::Code::Timeout, Failure::Code::Failed}));
}

TEST_F(WebRtcSessionTest, KeepsTheSignalsOfAnAttemptThatEndedFromTheNextOne) {
    std::vector<std::string> taken;
    connection.answers.signal = [&taken](std::string_view text) { taken.emplace_back(text); };
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->signal(2, writeSignal(kCandidate, 5));
    EXPECT_NO_THROW(session->connect(2)) << "A late candidate opened a connection.";

    const std::uint32_t attempt = tellOffer(*session);
    session->signal(2, writeSignal(kAnswer, attempt + 1));
    EXPECT_TRUE(taken.empty());
    session->signal(2, writeSignal(kAnswer, attempt));
    EXPECT_EQ(taken, std::vector<std::string>{std::string(kAnswer)});

    // The player whose app started again offers a new attempt, which takes the place of the connection that the other side still holds.
    report(platform::PeerConnectionsClient::EventKind::Opened);
    session->signal(2, writeSignal(kOffer, attempt + 1));
    EXPECT_EQ(taken.back(), kOffer);
    std::vector<Peer::EventKind> heard;
    peer.receive([&heard](const Peer::Event& event) { heard.push_back(event.kind); });
    EXPECT_EQ(heard, (std::vector<Peer::EventKind>{Peer::EventKind::Joined, Peer::EventKind::Left}));
}

// Two players who connect at the same moment end with one connection, whose offer comes from the player with the lower ID.
TEST_F(WebRtcSessionTest, MakesOneConnectionOfTwoPlayersWhoConnectAtOnce) {
    PairedPeerConnections pairs;
    const std::shared_ptr<WebRtcSession> first = WebRtcSession::create(pairs.getClient(), {});
    const std::shared_ptr<WebRtcSession> second = WebRtcSession::create(pairs.getClient(), {});
    const Peer firstPeer = first->addPeer(Peer::Role::Member, 1);
    const Peer secondPeer = second->addPeer(Peer::Role::Member, 2);
    first->connect(2);
    second->connect(1);
    for (int step = 0; step < 8; ++step) {
        pairs.step();
        first->receive([&second](const WebRtcSession::Event& event) { second->signal(1, event.text); });
        second->receive([&first](const WebRtcSession::Event& event) { first->signal(2, event.text); });
    }

    EXPECT_TRUE(first->reaches(2));
    EXPECT_TRUE(second->reaches(1));
}

TEST_F(WebRtcSessionTest, KeepsTheAddressesOfEachNetworkInsideItUnlessTheAppSharesThem) {
    std::vector<std::string> taken;
    connection.answers.signal = [&taken](std::string_view text) { taken.emplace_back(text); };
    const std::shared_ptr<WebRtcSession> session = WebRtcSession::create(connections.getClient(), {});
    const Peer peer = session->addPeer(Peer::Role::Member, 1);
    session->connect(2);
    const std::uint32_t attempt = tellOffer(*session);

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
        EXPECT_EQ(told.empty() ? std::string() : told.front().second, item.told.empty() ? std::string() : writeSignal(item.told, attempt));

        session->signal(2, writeSignal(item.signal, attempt));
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
    EXPECT_THROW(session->signal(3, writeSignal(kOffer, 9)), std::invalid_argument);
    EXPECT_THROW(session->connect(2), std::invalid_argument);
}

} // namespace haylen::net
