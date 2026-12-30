#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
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
#include "haylen/core/Log.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerContractTest.hpp"
#include "net/SessionGreeting.hpp"
#include "net/WebSocketProtocol.hpp"
#include "support/LogListener.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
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
            server->pump();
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

        // Opens a TCP connection to the server and hands it over with its address.
        [[nodiscard]] std::shared_ptr<varn::socket::ConnectAttempt> connectRaw(std::function<void(std::shared_ptr<varn::socket::TcpConnection>, const WebSocketProtocol::Address&)> opened) {
            const WebSocketProtocol::Address address = WebSocketProtocol::parseAddress("ws://127.0.0.1:" + std::to_string(server->getPort()));
            // clang-format off
            return varn::socket::SocketTransport::connectAsync(jobs.getScheduler(), address.host, address.port, 10000, 4096, [address, opened = std::move(opened)](std::shared_ptr<varn::socket::TcpConnection> connection, const varn::socket::Error& error) {
                ASSERT_TRUE(connection) << error.message;
                opened(std::move(connection), address);
            });
            // clang-format on
        }

        // Connects a stranger to the server, who greets it and never reads what the server answers.
        void connectStranger() {
            // clang-format off
            stranger = connectRaw([this](std::shared_ptr<varn::socket::TcpConnection> connection, const WebSocketProtocol::Address& address) {
                silent = std::move(connection);
                silent->sendAsync(WebSocketProtocol::makeRequest(address, WebSocketProtocol::makeKey(), {}) + WebSocketProtocol::makeFrame(WebSocketProtocol::Opcode::Text, "{}"), [](bool, const varn::socket::Error&) {});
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

    // A client that speaks the protocol by hand over a TCP connection, so a test sends what it wants and loses the connection without a word when it wants, which no `WebSocket` does.
    class Client final {
      public:
        Client(Harness& owner, const std::string& hello) : harness(owner), line(std::make_shared<Line>()) {
            // clang-format off
            attempt = harness.connectRaw([held = line, hello](std::shared_ptr<varn::socket::TcpConnection> connection, const WebSocketProtocol::Address& address) {
                held->connection = std::move(connection);
                held->connection->sendAsync(WebSocketProtocol::makeRequest(address, WebSocketProtocol::makeKey(), {}) + WebSocketProtocol::makeFrame(WebSocketProtocol::Opcode::Text, hello), [](bool, const varn::socket::Error&) {});
                Line::read(held);
            });
            // clang-format on
        }

        ~Client() {
            lose();
        }

        Client(const Client&) = delete;
        Client& operator=(const Client&) = delete;

        // Waits for the welcome of the server.
        [[nodiscard]] SessionGreeting::Welcome readWelcome() {
            harness.stepUntil([this] { return !line->texts.empty() || line->closedCode.has_value(); });
            return SessionGreeting::readWelcome(line->texts.empty() ? std::string_view() : line->texts.front(), WebSocketServer::kMaxMessageSize);
        }

        // Tells the server that the client has its key.
        void confirm() {
            send(WebSocketProtocol::Opcode::Text, SessionGreeting::kReady);
        }

        void send(WebSocketProtocol::Opcode opcode, std::string_view payload) {
            line->connection->sendAsync(WebSocketProtocol::makeFrame(opcode, payload), [](bool, const varn::socket::Error&) {});
        }

        void close() {
            line->connection->sendAsync(WebSocketProtocol::makeClose(WebSocketProtocol::kNormalClosure, {}), [](bool, const varn::socket::Error&) {});
        }

        // Ends the connection without a close, as a phone that loses its network does.
        void lose() {
            if (line->connection) {
                line->connection->close();
            }
        }

        // The code of the close that the server sent.
        [[nodiscard]] std::optional<int> getClosedCode() const noexcept {
            return line->closedCode;
        }

      private:
        // The connection with what arrived over it, which the read that waits holds too.
        struct Line {
            static constexpr int kMaxRead = 65536;

            std::shared_ptr<varn::socket::TcpConnection> connection;
            std::string bytes;
            bool upgraded = false;
            std::vector<std::string> texts;
            std::optional<int> closedCode;

            static void read(const std::shared_ptr<Line>& line) {
                // clang-format off
                line->connection->receiveAsync(kMaxRead, [line](bool arrived, const std::string& data, const varn::socket::Error&) {
                    if (!arrived || data.empty()) {
                        return;
                    }

                    line->bytes += data;
                    line->take();
                    read(line);
                });
                // clang-format on
            }

            void take() {
                constexpr std::string_view kHeadEnd = "\r\n\r\n";
                if (const std::size_t end = bytes.find(kHeadEnd); !upgraded && end != std::string::npos) {
                    bytes.erase(0, end + kHeadEnd.size());
                    upgraded = true;
                }

                while (upgraded) {
                    const WebSocketProtocol::Read next = WebSocketProtocol::readFrame(bytes, kMaxRead);
                    if (!next.frame) {
                        return;
                    }

                    bytes.erase(0, next.consumed);
                    if (next.frame->opcode == WebSocketProtocol::Opcode::Text) {
                        texts.push_back(next.frame->payload);
                    } else if (next.frame->opcode == WebSocketProtocol::Opcode::Close && next.frame->payload.size() >= 2) {
                        closedCode = (static_cast<unsigned char>(next.frame->payload[0]) << 8) | static_cast<unsigned char>(next.frame->payload[1]);
                    }
                }
            }
        };

        Harness& harness;
        std::shared_ptr<Line> line;
        std::shared_ptr<varn::socket::ConnectAttempt> attempt;
    };

    [[nodiscard]] static std::string greetAs(const SessionGreeting::Welcome& welcome) {
        return SessionGreeting::write(SessionGreeting::Hello{.player = welcome.player, .key = welcome.key});
    }

    // Waits for the next event of the server, which has to be of the kind and of the player.
    static void expectEvent(Harness& harness, const Peer& server, Peer::EventKind kind, std::uint32_t player) {
        const std::vector<PeerHarness::Received> events = harness.waitFor(server, 1);
        ASSERT_EQ(events.size(), 1U);
        EXPECT_EQ(events.front().kind, kind);
        EXPECT_EQ(events.front().player, player);
    }

    Harness harness;
};

INSTANTIATE_TEST_SUITE_P(WebSocketServer, PeerContractTest, ::testing::Values(&WebSocketServerTest::makeHarness));

TEST_F(WebSocketServerTest, WelcomesEachClientThatGreetsItWithItsId) {
    const Peer server = harness.getServer().addPeer();
    Client client(harness, "{}");
    const SessionGreeting::Welcome welcome = client.readWelcome();
    EXPECT_EQ(welcome.player, 2U);
    EXPECT_EQ(welcome.server, 1U);
    EXPECT_EQ(welcome.maxMessageSize, 4096U);
    EXPECT_EQ(welcome.key.size(), 64U);
    EXPECT_FALSE(welcome.returned);
    expectEvent(harness, server, Peer::EventKind::Joined, 2);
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

// A server names the file of its certificate that it cannot read before it listens, such as a key that is missing or empty.
TEST_F(WebSocketServerTest, NamesTheFileOfItsCertificateThatItCannotRead) {
    const test::TemporaryDirectory folder;
    const std::string certificate = (folder.getPath() / "certificate.pem").string();
    const std::string key = (folder.getPath() / "key.pem").string();
    // clang-format off
    const auto listen = [&] {
        Harness secured({.host = "127.0.0.1", .certificateFile = certificate, .keyFile = key});
        try {
            static_cast<void>(secured.getServer().addPeer());
        } catch (const std::runtime_error& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on

    constexpr std::string_view kSentence = "The server cannot read the file \"{}\" of \"{}\". Check that it exists, that it is not empty and that the user who runs the server may read it.";
    EXPECT_EQ(listen(), std::format(kSentence, certificate, "certificateFile"));
    test::TestFiles::write(certificate, "A certificate.");
    EXPECT_EQ(listen(), std::format(kSentence, key, "keyFile"));
    test::TestFiles::write(key, "");
    EXPECT_EQ(listen(), std::format(kSentence, key, "keyFile"));
}

TEST_F(WebSocketServerTest, DropsAClientThatBreaksTheForm) {
    const Peer server = harness.getServer().addPeer();
    for (const char* hello : {"Hello.", "[]", R"({"key":"ab"})", R"({"player":2,"key":7})"}) {
        SCOPED_TRACE(hello);
        const Client client(harness, hello);
        harness.stepUntil([&client] { return client.getClosedCode().has_value(); });
        EXPECT_EQ(client.getClosedCode(), 1002);
    }

    EXPECT_TRUE(harness.settle(server).empty());

    // A client that finished its greeting sends binary messages alone.
    Client client(harness, "{}");
    static_cast<void>(client.readWelcome());
    client.confirm();
    client.send(WebSocketProtocol::Opcode::Text, "Hello.");
    harness.stepUntil([&client] { return client.getClosedCode().has_value(); });
    EXPECT_EQ(client.getClosedCode(), 1003);
}

// A client that says nothing never becomes a player, and it leaves its place to others in time.
TEST_F(WebSocketServerTest, EndsAConnectionThatNeverGreetsIt) {
    double now = 0.0;
    Harness timed({.host = "127.0.0.1", .maxMessageSize = 4096, .clock = [&now] { return now; }});
    const Peer server = timed.getServer().addPeer();
    const std::shared_ptr<WebSocket> socket = timed.connect();
    Seen seen;
    watch(*socket, seen);
    timed.stepUntil([&socket] { return socket->getState() == WebSocket::State::Open; });
    now = WebSocketServer::kJoinTime - 0.1;
    static_cast<void>(timed.settle(server));
    EXPECT_FALSE(seen.closedCode.has_value());

    now = WebSocketServer::kJoinTime + 0.1;
    timed.stepUntil([&seen] { return seen.closedCode.has_value(); });
    EXPECT_EQ(seen.closedCode, 1002);
    EXPECT_TRUE(timed.settle(server).empty());
}

// The key of the last welcome is the only way back: it changes with every return, so one that somebody guessed, one from before the last return and one that somebody copied before it open nothing.
TEST_F(WebSocketServerTest, GivesAPlayerThatWasLostItsPlaceBackForItsKeyAlone) {
    const Peer server = harness.getServer().addPeer();
    Client first(harness, "{}");
    const SessionGreeting::Welcome welcome = first.readWelcome();
    first.confirm();
    expectEvent(harness, server, Peer::EventKind::Joined, 2);
    first.lose();
    expectEvent(harness, server, Peer::EventKind::Left, 2);

    Client second(harness, greetAs(welcome));
    const SessionGreeting::Welcome again = second.readWelcome();
    EXPECT_EQ(again.player, 2U);
    EXPECT_TRUE(again.returned);
    EXPECT_NE(again.key, welcome.key);
    second.confirm();
    expectEvent(harness, server, Peer::EventKind::Joined, 2);

    // The server hears the messages of the player that came back.
    std::vector<std::byte> packet;
    MessageFraming::writePacket(packet, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("again"));
    second.send(WebSocketProtocol::Opcode::Binary, std::string_view(reinterpret_cast<const char*>(packet.data()), packet.size()));
    expectEvent(harness, server, Peer::EventKind::Received, 2);

    std::uint32_t stranger = 3;
    for (const std::string& key : {welcome.key, std::string(64, 'a'), std::string("ab"), std::string()}) {
        Client thief(harness, greetAs({.player = 2, .key = key}));
        const SessionGreeting::Welcome refused = thief.readWelcome();
        EXPECT_EQ(refused.player, stranger);
        EXPECT_FALSE(refused.returned);
        expectEvent(harness, server, Peer::EventKind::Joined, stranger);
        thief.lose();
        expectEvent(harness, server, Peer::EventKind::Left, stranger);
        ++stranger;
    }

    EXPECT_FALSE(second.getClosedCode().has_value());
    EXPECT_NO_THROW(static_cast<void>(server.getStats(2)));
}

// A welcome that the network lost costs nobody the place, since the key before it stays good until the client tells that it has the new one.
TEST_F(WebSocketServerTest, TakesAPlayerBackWhoseWelcomeWasLost) {
    const Peer server = harness.getServer().addPeer();
    Client first(harness, "{}");
    const SessionGreeting::Welcome welcome = first.readWelcome();
    first.confirm();
    first.lose();
    ASSERT_EQ(harness.waitFor(server, 2).size(), 2U);

    Client second(harness, greetAs(welcome));
    EXPECT_TRUE(second.readWelcome().returned);
    second.lose();
    ASSERT_EQ(harness.waitFor(server, 2).size(), 2U);

    Client third(harness, greetAs(welcome));
    EXPECT_EQ(third.readWelcome().player, 2U);
}

// The client notices a loss before the server, so its new connection takes the place of the one that the server still holds, and the peer hears the player leave and join.
TEST_F(WebSocketServerTest, TakesAPlayerBackWhoseOldConnectionItStillHolds) {
    const Peer server = harness.getServer().addPeer();
    Client first(harness, "{}");
    const SessionGreeting::Welcome welcome = first.readWelcome();
    first.confirm();
    expectEvent(harness, server, Peer::EventKind::Joined, 2);

    Client second(harness, greetAs(welcome));
    EXPECT_EQ(second.readWelcome().player, 2U);
    const std::vector<PeerHarness::Received> events = harness.waitFor(server, 2);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[1].kind, Peer::EventKind::Joined);
    EXPECT_EQ(events[1].player, 2U);
    harness.stepUntil([&first] { return first.getClosedCode().has_value(); });
    EXPECT_TRUE(harness.settle(server).empty());
}

// A place ends with its window, with a server that takes nobody back, and at once for a player that closed its connection or that the server disconnected.
TEST_F(WebSocketServerTest, HoldsThePlaceOfAPlayerOnlyWhileItMayComeBack) {
    enum class End : std::uint8_t {
        Window,
        NoWindow,
        Closed,
        Disconnected,
    };
    for (const End end : {End::Window, End::NoWindow, End::Closed, End::Disconnected}) {
        SCOPED_TRACE(static_cast<int>(end));
        double now = 0.0;
        Harness timed({.host = "127.0.0.1", .maxMessageSize = 4096, .resumeWindow = end == End::NoWindow ? 0.0 : 5.0, .clock = [&now] { return now; }});
        const Peer server = timed.getServer().addPeer();
        Client first(timed, "{}");
        const SessionGreeting::Welcome welcome = first.readWelcome();
        EXPECT_EQ(welcome.key.empty(), end == End::NoWindow);
        expectEvent(timed, server, Peer::EventKind::Joined, 2);
        if (end == End::Closed) {
            first.close();
        } else if (end == End::Disconnected) {
            server.disconnect(2);
        } else {
            first.lose();
        }

        expectEvent(timed, server, Peer::EventKind::Left, 2);
        now = end == End::Window ? 5.1 : 0.0;
        if (end == End::Window) {
            timed.step();
            EXPECT_EQ(PeerHarness::fatesAt(server), std::vector<std::string>{"left"});
        }

        Client second(timed, greetAs(welcome));
        const SessionGreeting::Welcome refused = second.readWelcome();
        EXPECT_EQ(refused.player, 3U);
        EXPECT_FALSE(refused.returned);
    }
}

// The place of a player that was lost turns no new player away, and beyond as many places as connections the one that waits longest goes.
TEST_F(WebSocketServerTest, HoldsAsManyPlacesAsConnectionsAndTurnsNobodyAwayForThem) {
    Harness small({.host = "127.0.0.1", .maxMessageSize = 4096, .maxConnections = 1});
    const Peer server = small.getServer().addPeer();
    std::vector<SessionGreeting::Welcome> welcomes;
    for (const std::uint32_t player : {2U, 3U}) {
        Client client(small, "{}");
        welcomes.push_back(client.readWelcome());
        client.confirm();
        expectEvent(small, server, Peer::EventKind::Joined, player);
        client.lose();
        const std::vector<PeerHarness::Received> events = small.waitFor(server, player - 1);
        ASSERT_EQ(events.size(), player - 1);
        EXPECT_EQ(events.front().player, player);
        EXPECT_EQ(events.back().player, 2U);
    }

    Client second(small, greetAs(welcomes[1]));
    EXPECT_TRUE(second.readWelcome().returned);
    second.confirm();
    expectEvent(small, server, Peer::EventKind::Joined, 3);
    second.lose();
    expectEvent(small, server, Peer::EventKind::Left, 3);

    // The place of the player that left first made room for the other one.
    Client first(small, greetAs(welcomes[0]));
    const SessionGreeting::Welcome refused = first.readWelcome();
    EXPECT_EQ(refused.player, 4U);
    EXPECT_FALSE(refused.returned);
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
    std::string told;
    // clang-format off
    const test::LogListener log([&told](core::Log::Level, std::string_view line) { told += std::string(line) + "\n"; });
    // clang-format on
    Harness asking({.host = "127.0.0.1", .maxMessageSize = 4096, .keepAlive = 0.5F});
    const Peer server = asking.getServer().addPeer();
    const Peer quiet = asking.connect()->addPeer();
    ASSERT_EQ(asking.waitFor(server, 1).size(), 1U);
    asking.connectStranger();

    const std::vector<PeerHarness::Received> events = asking.waitFor(server, 2);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[1].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[1].player, 3U);
    EXPECT_NE(told.find("The player 3 lost its connection to the WebSocket server. The peer did not answer a ping in time."), std::string::npos) << told;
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
            // The greeting of the client comes first, and then the close with which it turns away.
            std::ignore = socket.receive();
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

// The peer of a socket that reconnects greets the server with its last key, so it comes back as the same player, and as a new one when the server started again, also under the same ID.
TEST_F(WebSocketServerTest, BringsThePeerOfASocketThatReconnectsBack) {
    std::mutex mutex;
    std::vector<std::string> greetings;
    // clang-format off
    const test::LoopbackServer dropping([&mutex, &greetings](test::LoopbackPeer& connection) {
        test::LoopbackWebSocket socket(connection);
        const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
        if (!request || !socket.accept(*request)) {
            return;
        }

        const std::optional<test::LoopbackWebSocket::Frame> hello = socket.receive();
        if (!hello) {
            return;
        }

        std::size_t number = 0;
        {
            const std::scoped_lock lock(mutex);
            greetings.push_back(hello->payload);
            number = greetings.size();
        }

        // The third welcome is the one of a server that started again, which gives the first ID once more.
        socket.send(test::LoopbackWebSocket::Opcode::Text, std::format(R"({{"player":2,"server":1,"maxMessageSize":64,"key":"k{}","returned":{}}})", number, number == 2));
        std::ignore = socket.receive();
        if (number == 3) {
            std::ignore = socket.receive();
        }
    });
    // clang-format on
    std::string printed;
    test::LogListener log([&printed](core::Log::Level, std::string_view message) { printed += std::string(message) + "\n"; });
    const std::shared_ptr<WebSocket> socket = harness.connect(dropping.getUrl("ws"), {.reconnect = {.enabled = true, .initialDelay = 0.0F}});
    const Peer client = socket->addPeer();
    const std::vector<PeerHarness::Received> events = harness.waitFor(client, 5);
    ASSERT_EQ(events.size(), 5U);
    for (std::size_t index = 0; index < events.size(); ++index) {
        EXPECT_EQ(events[index].kind, index % 2 == 0 ? Peer::EventKind::Joined : Peer::EventKind::Left) << index;
    }

    const std::scoped_lock lock(mutex);
    EXPECT_EQ(greetings, (std::vector<std::string>{"{}", R"({"key":"k1","player":2})", R"({"key":"k2","player":2})"}));
    log.stop();
    EXPECT_NE(printed.find("no longer holds the place of the player 2"), std::string::npos) << printed;
    EXPECT_EQ(printed.find("k2"), std::string::npos) << printed;
}

// A socket that waited to come back and gave up tells its peer once more that the server left.
TEST_F(WebSocketServerTest, TellsThePeerOfASocketThatGivesUpThatItsServerIsGone) {
    std::atomic<int> connections = 0;
    // clang-format off
    const test::LoopbackServer leaving([&connections](test::LoopbackPeer& connection) {
        test::LoopbackWebSocket socket(connection);
        const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
        if (!request || ++connections > 1 || !socket.accept(*request)) {
            return;
        }

        std::ignore = socket.receive();
        socket.send(test::LoopbackWebSocket::Opcode::Text, R"({"player":2,"server":1,"maxMessageSize":64,"key":"k","returned":false})");
        std::ignore = socket.receive();
    });
    // clang-format on
    const std::shared_ptr<WebSocket> socket = harness.connect(leaving.getUrl("ws"), {.reconnect = {.enabled = true, .initialDelay = 0.0F, .maxAttempts = 1}});
    const Peer client = socket->addPeer();
    harness.stepUntil([&socket] { return socket->getState() == WebSocket::State::Closed; });
    EXPECT_EQ(PeerHarness::fatesAt(client), (std::vector<std::string>{"joined", "mayReturn", "left"}));
}

// A player that the server disconnected joins again as another one.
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
