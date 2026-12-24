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
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "net/PeerContractTest.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"

namespace haylen::net {

class WebSocketServerTest : public ::testing::Test {
  public:
    // A WebSocket server on this machine with clients whose WebSockets connect to it, all on the event loop of one job system, which each step polls before it pumps the sockets.
    class Harness final : public PeerHarness {
      public:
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

        [[nodiscard]] WebSocketServer& getServer() noexcept {
            return *server;
        }

      private:
        static constexpr std::chrono::milliseconds kPollBudget{5};

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        std::shared_ptr<WebSocketServer> server = WebSocketServer::create(jobs, {.host = "127.0.0.1", .port = 0, .maxMessageSize = 4096});
        std::vector<std::shared_ptr<WebSocket>> sockets;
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
}

TEST_F(WebSocketServerTest, RefusesAPeerOnASocketThatReconnects) {
    const Peer server = harness.getServer().addPeer();
    const std::shared_ptr<WebSocket> socket = harness.connect({}, {.reconnect = {.enabled = true}});
    EXPECT_THROW(static_cast<void>(socket->addPeer()), std::logic_error);
}

} // namespace haylen::net
