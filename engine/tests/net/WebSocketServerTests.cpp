#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerContractTest.hpp"
#include "net/WebSocketProtocol.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

class WebSocketServerTest : public ::testing::Test {
  public:
    // A WebSocket server on this machine with clients whose WebSockets connect to it, all on the event loop of one job system, which each step polls before it pumps the sockets.
    class Harness final : public PeerHarness {
      public:
        explicit Harness(const WebSocketServer::Options& options = {.host = "127.0.0.1", .maxMessageSize = 4096}) : server(WebSocketServer::create(jobs, options)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "WebSocketServer";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(server->addPeer());
            for (std::size_t index = 0; index < clients; ++index) {
                peers.push_back(connect()->addPeer());
            }

            return peers;
        }

        void step() override {
            std::ignore = jobs.poll(kPollBudget);
            for (const std::shared_ptr<WebSocket>& socket : sockets) {
                socket->pump();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // Connects a WebSocket to the server, which must hold its peer.
        [[nodiscard]] std::shared_ptr<WebSocket> connect(const std::string& url = {}, WebSocket::Options options = {}) {
            const std::string address = url.empty() ? "ws://127.0.0.1:" + std::to_string(server->getPort()) : url;
            sockets.push_back(std::make_shared<WebSocket>(jobs, address, std::move(options)));
            return sockets.back();
        }

        // Steps until the condition holds, and fails the test once the bound runs out.
        void stepUntil(const std::function<bool()>& done) {
            for (int index = 0; index < kMaxSteps && !done(); ++index) {
                step();
            }

            EXPECT_TRUE(done());
        }

        // Connects a stranger to the server, who asks for a WebSocket and never reads what the server answers.
        void connectStranger() {
            const WebSocketProtocol::Address address = WebSocketProtocol::parseAddress("ws://127.0.0.1:" + std::to_string(server->getPort()));
            // clang-format off
            stranger = varn::socket::SocketTransport::connectAsync(jobs.getScheduler(), address.host, address.port, 10000, 4096, [this, address](std::shared_ptr<varn::socket::TcpConnection> connection, const varn::socket::Error& error) {
                ASSERT_TRUE(connection) << error.message;
                silent = std::move(connection);
                silent->sendAsync(WebSocketProtocol::makeRequest(address, WebSocketProtocol::makeKey(), {}), [](bool, const varn::socket::Error&) {});
            });
            // clang-format on
        }

        [[nodiscard]] WebSocketServer& getServer() noexcept {
            return *server;
        }

      private:
        static constexpr std::chrono::milliseconds kPollBudget{5};

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        std::shared_ptr<WebSocketServer> server;
        std::vector<std::shared_ptr<WebSocket>> sockets;
        std::shared_ptr<varn::socket::ConnectAttempt> stranger;
        std::shared_ptr<varn::socket::TcpConnection> silent;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // Records what a socket delivered to the app.
    struct Seen {
        std::vector<std::string> messages;
        std::string failure;
        std::optional<int> closedCode;
    };

    static void watch(WebSocket& socket, Seen& seen) {
        // clang-format off
        socket.received.connect([&seen](std::string_view data, bool binary) {
            seen.messages.push_back((binary ? "binary " : "text ") + std::string(data));
        });
        // clang-format on
        socket.failed.connect([&seen](const Failure& reason) { seen.failure = reason.message; });
        socket.closed.connect([&seen](int code, std::string_view) { seen.closedCode = code; });
    }

    Harness harness;
};

INSTANTIATE_TEST_SUITE_P(WebSocketServer, PeerContractTest, ::testing::Values(&WebSocketServerTest::makeHarness));

TEST_F(WebSocketServerTest, WelcomesEachClientWithItsIdBeforeAnyMessage) {
    const Peer server = harness.getServer().addPeer();
    const std::shared_ptr<WebSocket> socket = harness.connect();
    Seen seen;
    watch(*socket, seen);

    harness.stepUntil([&seen] { return !seen.messages.empty(); });
    ASSERT_EQ(seen.messages.size(), 1U);
    EXPECT_EQ(seen.messages[0], R"(text {"player":2,"server":1,"maxMessageSize":4096})");
}

TEST_F(WebSocketServerTest, ListensWhileItHoldsItsPeer) {
    WebSocketServer& server = harness.getServer();
    EXPECT_EQ(server.getPort(), 0);

    std::optional<Peer> peer(server.addPeer());
    EXPECT_GT(server.getPort(), 0);
    EXPECT_THROW(static_cast<void>(server.addPeer()), std::logic_error);

    peer.reset();
    EXPECT_EQ(server.getPort(), 0);
    const Peer next = server.addPeer();
    EXPECT_GT(server.getPort(), 0);

    // The loop hears the end of the first listener, and a job that fails there fails the harness.
    harness.step();
}

TEST_F(WebSocketServerTest, DropsAClientThatSendsText) {
    const Peer server = harness.getServer().addPeer();
    const std::shared_ptr<WebSocket> socket = harness.connect();
    Seen seen;
    watch(*socket, seen);
    socket->opened.connect([&socket] { socket->send("Hello."); });

    const std::vector<PeerHarness::Received> events = harness.waitFor(server, 2);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Joined);
    EXPECT_EQ(events[1].kind, Peer::EventKind::Left);

    harness.stepUntil([&seen] { return seen.closedCode.has_value(); });
    EXPECT_EQ(seen.closedCode, 1003);
}

// A stranger who reads nothing leaves once too much waits for it, and no send of the server fails before that or touches the client that left.
TEST_F(WebSocketServerTest, LetsAClientGoThatNeverReads) {
    const Peer server = harness.getServer().addPeer();
    harness.connectStranger();
    ASSERT_EQ(harness.waitFor(server, 1).size(), 1U);

    // The backlog counts whole packets and the welcome, which may still wait, so the test counts the packets too.
    const std::vector<std::byte> message(4096);
    std::uint64_t sent = 0;
    bool reached = true;
    while (reached && sent < 4 * PeerBacklog::kMaxBytes) {
        try {
            server.send(2, Peer::Channel::ReliableOrdered, message);
            sent += message.size() + MessageFraming::kPacketHeaderSize;
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), HAYLEN_RESULT_NOT_FOUND);
            reached = false;
        }
    }

    EXPECT_FALSE(reached);
    EXPECT_GT(sent, PeerBacklog::kMaxBytes);
    const std::vector<PeerHarness::Received> events = harness.waitFor(server, 1);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Left);
}

// A player whose laptop closed gives no sign of life, so the match goes on without it, while a player who has nothing to say stays.
TEST_F(WebSocketServerTest, LetsAClientGoThatGivesNoSignOfLife) {
    Harness asking({.host = "127.0.0.1", .maxMessageSize = 4096, .keepAlive = 0.5F});
    const Peer server = asking.getServer().addPeer();
    const Peer quiet = asking.connect()->addPeer();
    ASSERT_EQ(asking.waitFor(server, 1).size(), 1U);
    asking.connectStranger();

    const std::vector<PeerHarness::Received> events = asking.waitFor(server, 2);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[1].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[1].player, 3U);
    EXPECT_NO_THROW(static_cast<void>(server.getStats(2)));
}

TEST_F(WebSocketServerTest, RefusesAClientBeyondItsConnections) {
    Harness limited({.host = "127.0.0.1", .maxMessageSize = 4096, .maxConnections = 1});
    const Peer server = limited.getServer().addPeer();
    const Peer first = limited.connect()->addPeer();
    ASSERT_EQ(limited.waitFor(server, 1).size(), 1U);

    const std::shared_ptr<WebSocket> late = limited.connect();
    Seen seen;
    watch(*late, seen);
    limited.stepUntil([&seen] { return seen.closedCode.has_value(); });
    EXPECT_NE(seen.failure.find("503"), std::string::npos) << seen.failure;
    EXPECT_TRUE(limited.settle(server).empty());
}

TEST_F(WebSocketServerTest, TellsEveryClientThatTheServerLeft) {
    std::vector<Peer> peers = harness.startSession(2);
    const std::uint32_t server = peers[0].getLocalPlayer();
    peers.erase(peers.begin());

    for (const Peer& client : peers) {
        const std::vector<PeerHarness::Received> events = harness.waitFor(client, 1);
        ASSERT_EQ(events.size(), 1U);
        EXPECT_EQ(events[0].kind, Peer::EventKind::Left);
        EXPECT_EQ(events[0].player, server);
    }
}

TEST_F(WebSocketServerTest, RefusesAServerThatSendsNoWelcome) {
    // clang-format off
    const test::LoopbackServer plain([](test::LoopbackPeer& connection) {
        test::LoopbackWebSocket socket(connection);
        const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
        if (request && socket.accept(*request)) {
            socket.send(test::LoopbackWebSocket::Opcode::Binary, "state");
            std::ignore = socket.receive();
        }
    });
    // clang-format on
    const std::shared_ptr<WebSocket> socket = harness.connect(plain.getUrl("ws"));
    Seen seen;
    watch(*socket, seen);
    const Peer client = socket->addPeer();

    harness.stepUntil([&seen] { return seen.closedCode.has_value(); });
    EXPECT_NE(seen.failure.find("is no server of a session of players"), std::string::npos) << seen.failure;
    EXPECT_TRUE(seen.messages.empty());
    EXPECT_EQ(client.getLocalPlayer(), 0U);

    std::vector<PeerHarness::Received> events;
    PeerHarness::take(client, events);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[0].player, 0U);
}

// The peer of a socket that reconnects leaves its server and joins it again as another player.
TEST_F(WebSocketServerTest, JoinsAgainOverASocketThatReconnects) {
    const Peer server = harness.getServer().addPeer();
    const std::shared_ptr<WebSocket> socket = harness.connect({}, {.reconnect = {.enabled = true, .initialDelay = 0.0F}});
    const Peer client = socket->addPeer();
    ASSERT_EQ(harness.waitFor(client, 1).front().kind, Peer::EventKind::Joined);
    ASSERT_EQ(harness.waitFor(server, 1).front().player, 2U);
    server.disconnect(2);

    const std::vector<PeerHarness::Received> events = harness.waitFor(client, 2);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[1].kind, Peer::EventKind::Joined);
    EXPECT_EQ(client.getLocalPlayer(), 3U);

    client.send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("again"));
    const std::vector<PeerHarness::Received> heard = harness.waitFor(server, 3);
    ASSERT_EQ(heard.size(), 3U);
    EXPECT_EQ(heard.back().player, 3U);
    EXPECT_EQ(heard.back().data, "again");
}

} // namespace haylen::net
