#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/ConnectToken.hpp"
#include "haylen/net/UdpSession.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/NetworkEndpoint.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerContractTest.hpp"
#include "net/StunMessage.hpp"

namespace haylen::net {

class UdpSessionTest : public ::testing::Test {
  public:
    // A server and its clients on ports of this machine, all on the event loop of one job system, which each step polls before it updates the sessions with the time of a steady clock, as the frames of the network plugin do.
    class Harness final : public PeerHarness {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "UdpSession";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(addServer({}));
            for (std::size_t index = 0; index < clients; ++index) {
                peers.push_back(addClient({}));
            }

            return peers;
        }

        void step() override {
            stepExcept({});
        }

        // Steps every session but the skipped ones, whose apps hold their frames, such as apps in the background.
        void stepExcept(std::initializer_list<const UdpSession*> skipped) {
            std::ignore = jobs.poll(kPollBudget);
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            for (const std::shared_ptr<UdpSession>& session : sessions) {
                if (std::ranges::find(skipped, session.get()) == skipped.end()) {
                    session->update(now);
                }
            }

            for (const std::function<void()>& pump : pumps) {
                pump();
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // Steps until the condition holds, and fails the test once the bound runs out.
        void stepUntil(const std::function<bool()>& done) {
            for (int index = 0; index < kMaxSteps && !done(); ++index) {
                step();
            }

            EXPECT_TRUE(done());
        }

        // Adds the peer of a server on a port that the system picks, once its socket bound it.
        [[nodiscard]] Peer addServer(UdpSession::Options options) {
            options.role = Peer::Role::Server;
            options.host = "127.0.0.1";
            server = UdpSession::create(jobs, std::move(options));
            sessions.push_back(server);
            Peer peer = server->addPeer();
            stepUntil([this] { return server->getPort() > 0; });
            return peer;
        }

        // Adds the peer of a client of the server, or of the port that the options name.
        [[nodiscard]] Peer addClient(UdpSession::Options options) {
            options.role = Peer::Role::Client;
            options.host = options.host.empty() ? "127.0.0.1" : options.host;
            options.port = options.port == 0 ? server->getPort() : options.port;
            sessions.push_back(UdpSession::create(jobs, std::move(options)));
            return sessions.back()->addPeer();
        }

        // Pumps a socket of the test in every step.
        void addPump(std::function<void()> pump) {
            pumps.push_back(std::move(pump));
        }

        [[nodiscard]] core::JobSystem& getJobs() noexcept {
            return jobs;
        }

        [[nodiscard]] UdpSession& getSession(std::size_t index) noexcept {
            return *sessions[index];
        }

        [[nodiscard]] UdpSession& getLastSession() noexcept {
            return *sessions.back();
        }

      private:
        static constexpr std::chrono::milliseconds kPollBudget{5};

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        std::shared_ptr<UdpSession> server;
        std::vector<std::shared_ptr<UdpSession>> sessions;
        std::vector<std::function<void()>> pumps;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // A relay between a client and the server, which forwards the packets of the client from one of two sockets, so the server sees the address of the client change, as a phone that moves from Wi-Fi to mobile data shows. It keeps the sealed packets of the client while it records and counts the packets that the server sends to each socket.
    struct Relay {
        std::unique_ptr<UdpSocket> front;
        std::array<std::unique_ptr<UdpSocket>, 2> backs;
        std::size_t current = 0;
        std::string clientHost;
        int clientPort = 0;
        bool recording = false;
        std::vector<std::vector<std::uint8_t>> recorded;
        std::array<int, 2> answers{};
    };

    // The data packets of a session have the kind 5.
    // How long a player may stay silent, in seconds, which a busy machine that holds the test up for a moment never reaches.
    static constexpr double kSilence = 1.0;
    static constexpr std::uint8_t kDataKind = 5;

    [[nodiscard]] static std::vector<std::string> describe(const std::vector<PeerHarness::Received>& events) {
        std::vector<std::string> lines;
        for (const PeerHarness::Received& event : events) {
            lines.push_back(std::string(core::EnumNames<Peer::EventKind>::name(event.kind)) + " " + std::to_string(event.player) + (event.data.empty() ? "" : " " + event.data));
        }

        return lines;
    }

    // Tells the kind of a notice, the code of a failure and the sentence.
    [[nodiscard]] static std::string describe(const UdpSession::Event& event) {
        const std::string kind(core::EnumNames<UdpSession::EventKind>::name(event.kind));
        const std::string code = event.kind == UdpSession::EventKind::Failed ? " " + std::string(core::EnumNames<Failure::Code>::name(event.code)) : "";
        return kind + code + " " + std::string(event.message);
    }

    [[nodiscard]] static std::vector<std::string> takeNotices(UdpSession& session) {
        std::vector<std::string> notices;
        session.receive([&notices](const UdpSession::Event& event) { notices.push_back(describe(event)); });
        return notices;
    }

    // Steps until the session tells the app something, and answers what it told.
    [[nodiscard]] std::vector<std::string> waitForNotices(UdpSession& session) {
        std::vector<std::string> notices;
        // clang-format off
        harness.stepUntil([&] {
            std::vector<std::string> taken = takeNotices(session);
            notices.insert(notices.end(), taken.begin(), taken.end());
            return !notices.empty();
        });
        // clang-format on
        return notices;
    }

    [[nodiscard]] std::string describeServer() {
        return "The server at \"127.0.0.1:" + std::to_string(harness.getSession(0).getPort()) + "\"";
    }

    [[nodiscard]] static std::int64_t getUnixTime() {
        return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    }

    void startRelay(Relay& relay) {
        relay.front = std::make_unique<UdpSocket>(harness.getJobs(), UdpSocket::Options{.host = "127.0.0.1"});
        for (std::unique_ptr<UdpSocket>& back : relay.backs) {
            back = std::make_unique<UdpSocket>(harness.getJobs(), UdpSocket::Options{.host = "127.0.0.1"});
        }

        const int serverPort = harness.getSession(0).getPort();
        // clang-format off
        std::ignore = relay.front->received.connect([&relay, serverPort](std::span<const std::uint8_t> bytes, std::string_view host, int port) {
            relay.clientHost = host;
            relay.clientPort = port;
            if (relay.recording && !bytes.empty() && bytes[0] == kDataKind) {
                relay.recorded.emplace_back(bytes.begin(), bytes.end());
            }
            relay.backs[relay.current]->send("127.0.0.1", serverPort, bytes);
        });
        for (std::size_t index = 0; index < relay.backs.size(); ++index) {
            std::ignore = relay.backs[index]->received.connect([&relay, index](std::span<const std::uint8_t> bytes, std::string_view, int) {
                ++relay.answers[index];
                relay.front->send(relay.clientHost, relay.clientPort, bytes);
            });
        }
        harness.addPump([&relay] {
            relay.front->pump();
            for (const std::unique_ptr<UdpSocket>& back : relay.backs) {
                back->pump();
            }
        });
        // clang-format on

        const auto open = [](const std::unique_ptr<UdpSocket>& socket) { return socket->getState() == UdpSocket::State::Open; };
        harness.stepUntil([&relay, &open] { return open(relay.front) && open(relay.backs[0]) && open(relay.backs[1]); });
    }

    Harness harness;
};

INSTANTIATE_TEST_SUITE_P(UdpSession, PeerContractTest, ::testing::Values(&UdpSessionTest::makeHarness));

// A client that falls silent for longer than the timeout, such as an app in the background, leaves, and it joins again as the same player within the window to resume, while both sides hear it leave and join.
TEST_F(UdpSessionTest, ResumesAPlayerThatFellSilent) {
    const Peer server = harness.addServer({.timeout = kSilence, .resumeWindow = 5.0});
    const Peer client = harness.addClient({.timeout = kSilence, .resumeWindow = 5.0});
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"joined 2"}));
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"joined 1"}));

    std::vector<PeerHarness::Received> serverEvents;
    for (int index = 0; index < PeerHarness::kMaxSteps && serverEvents.empty(); ++index) {
        harness.stepExcept({&harness.getSession(1)});
        PeerHarness::take(server, serverEvents);
    }

    EXPECT_EQ(describe(serverEvents), (std::vector<std::string>{"left 2"}));
    EXPECT_EQ(describe(harness.waitFor(client, 2)), (std::vector<std::string>{"left 1", "joined 1"}));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"joined 2"}));
    EXPECT_EQ(client.getLocalPlayer(), 2U);

    client.send(UdpSession::kServerPlayer, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Back."));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"received 2 Back."}));
}

// The place of a player that fell silent turns no new player away, and beyond as many places as connections the one that waits longest goes.
TEST_F(UdpSessionTest, HoldsAsManyPlacesAsConnectionsAndTurnsNobodyAwayForThem) {
    const Peer server = harness.addServer({.maxConnections = 1, .timeout = kSilence, .resumeWindow = 5.0});
    std::vector<PeerHarness::Received> events;
    std::vector<Peer> clients;
    // clang-format off
    const auto hear = [&](std::initializer_list<const UdpSession*> silent) {
        events.clear();
        for (int index = 0; index < PeerHarness::kMaxSteps && events.empty(); ++index) {
            harness.stepExcept(silent);
            PeerHarness::take(server, events);
        }
        return describe(events);
    };
    // clang-format on

    clients.push_back(harness.addClient({.timeout = kSilence, .resumeWindow = 5.0}));
    UdpSession& first = harness.getSession(1);
    EXPECT_EQ(hear({}), (std::vector<std::string>{"joined 2"}));
    EXPECT_EQ(hear({&first}), (std::vector<std::string>{"left 2"}));

    clients.push_back(harness.addClient({.timeout = kSilence, .resumeWindow = 5.0}));
    UdpSession& second = harness.getSession(2);
    EXPECT_EQ(hear({&first}), (std::vector<std::string>{"joined 3"}));
    EXPECT_EQ(hear({&first, &second}), (std::vector<std::string>{"left 3", "left 2"}));

    EXPECT_EQ(hear({&first}), (std::vector<std::string>{"joined 3"}));
    EXPECT_EQ(waitForNotices(first), (std::vector<std::string>{"failed sessionExpired " + describeServer() + " no longer knows the player 2, whose time to join again ran out."}));
    EXPECT_EQ(PeerHarness::fatesAt(clients.front()), (std::vector<std::string>{"joined", "mayReturn", "left"}));
}

// Whoever keeps the place of a player hears once more that it left when the window ran out, on the server while the player stays away and on the player while the server does.
TEST_F(UdpSessionTest, TellsWhoeverWaitsThatTheWindowRanOut) {
    for (const bool serverWaits : {true, false}) {
        SCOPED_TRACE(serverWaits);
        Harness waiting;
        const Peer server = waiting.addServer({.timeout = kSilence, .resumeWindow = kSilence});
        const Peer client = waiting.addClient({.timeout = kSilence, .resumeWindow = kSilence});
        static_cast<void>(waiting.waitFor(server, 1));
        static_cast<void>(waiting.waitFor(client, 1));

        const UdpSession& away = waiting.getSession(serverWaits ? 1 : 0);
        std::vector<std::string> fates;
        for (int index = 0; index < PeerHarness::kMaxSteps && fates.size() < 2; ++index) {
            waiting.stepExcept({&away});
            for (std::string& fate : PeerHarness::fatesAt(serverWaits ? server : client)) {
                fates.push_back(std::move(fate));
            }
        }

        EXPECT_EQ(fates, (std::vector<std::string>{"mayReturn", "left"}));
    }
}

// A client keeps its connection when its packets start to come from another address, and the server answers it there.
TEST_F(UdpSessionTest, FollowsAClientThatChangesItsAddress) {
    const Peer server = harness.addServer({});
    Relay relay;
    startRelay(relay);
    const Peer client = harness.addClient({.port = relay.front->getPort()});
    static_cast<void>(harness.waitFor(server, 1));
    static_cast<void>(harness.waitFor(client, 1));

    client.send(UdpSession::kServerPlayer, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("From Wi-Fi."));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"received 2 From Wi-Fi."}));

    relay.current = 1;
    client.send(UdpSession::kServerPlayer, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("From mobile data."));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"received 2 From mobile data."}));
    server.send(2, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Heard you."));
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"received 1 Heard you."}));
}

// A server that holds as many clients as it takes refuses the next one, which hears why.
TEST_F(UdpSessionTest, RefusesAClientOnceTheServerIsFull) {
    const Peer server = harness.addServer({.maxConnections = 1});
    const Peer first = harness.addClient({});
    static_cast<void>(harness.waitFor(first, 1));

    const Peer second = harness.addClient({});
    EXPECT_EQ(waitForNotices(harness.getSession(2)), (std::vector<std::string>{"failed serverFull " + describeServer() + " holds as many players as it takes."}));
    EXPECT_EQ(describe(harness.settle(second)), std::vector<std::string>{"left 1"});
    EXPECT_EQ(second.getLocalPlayer(), 0U);
}

// A server sends a new player a whole level at once, far more than a connection holds, and every message arrives in its order.
TEST_F(UdpSessionTest, KeepsTheMessagesOfABurstUntilTheClientTakesThem) {
    const Peer server = harness.addServer({});
    const Peer client = harness.addClient({});
    static_cast<void>(harness.waitFor(server, 1));
    static_cast<void>(harness.waitFor(client, 1));

    constexpr std::size_t kMessages = 8;
    for (std::size_t index = 0; index < kMessages; ++index) {
        const std::string message(200000, static_cast<char>('a' + index));
        server.send(2, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(message));
    }

    const std::vector<PeerHarness::Received> events = harness.waitFor(client, kMessages);
    ASSERT_EQ(events.size(), kMessages);
    for (std::size_t index = 0; index < kMessages; ++index) {
        ASSERT_EQ(events[index].data, std::string(200000, static_cast<char>('a' + index)));
    }
}

// A client that takes nothing leaves the server once too much waits for it, and no send of the server fails before that.
TEST_F(UdpSessionTest, LetsAClientGoThatTakesNoMessages) {
    const Peer server = harness.addServer({});
    const Peer client = harness.addClient({});
    static_cast<void>(harness.waitFor(server, 1));

    const std::vector<std::byte> message(262144);
    std::uint64_t sent = 0;
    bool reached = true;
    while (reached && sent < 4 * PeerBacklog::kMaxBytes) {
        try {
            server.send(2, Peer::Channel::ReliableOrdered, message);
            sent += message.size();
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), HAYLEN_RESULT_NOT_FOUND);
            reached = false;
        }
    }

    EXPECT_FALSE(reached);
    EXPECT_GT(sent, PeerBacklog::kMaxBytes);
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"left 2"}));
}

// A client whose server never answers gives up once the timeout passed, with a sentence that names the address.
TEST_F(UdpSessionTest, GivesUpWhenNoServerAnswers) {
    UdpSocket silent(harness.getJobs(), {.host = "127.0.0.1"});
    harness.addPump([&silent] { silent.pump(); });
    harness.stepUntil([&silent] { return silent.getState() == UdpSocket::State::Open; });

    const std::shared_ptr<UdpSession> session = UdpSession::create(harness.getJobs(), {.role = Peer::Role::Client, .host = "127.0.0.1", .port = silent.getPort(), .timeout = 0.3});
    const Peer client = session->addPeer();
    std::vector<std::string> notices;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (notices.empty() && std::chrono::steady_clock::now() < deadline) {
        harness.step();
        session->update(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
        notices = takeNotices(*session);
    }

    EXPECT_EQ(notices, (std::vector<std::string>{"failed timeout No server of a session answered at \"127.0.0.1:" + std::to_string(silent.getPort()) + "\" within 0.3 seconds."}));
    std::vector<PeerHarness::Received> events;
    PeerHarness::take(client, events);
    EXPECT_EQ(describe(events), std::vector<std::string>{"left 1"});
}

// The name of this machine may give the address of IPv6 first, where the server does not listen, so the client goes on to the next one.
TEST_F(UdpSessionTest, JoinsAServerByItsNameAtTheAddressThatAnswers) {
    const Peer server = harness.addServer({});
    const Peer client = harness.addClient({.host = "localhost"});
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"joined 1"}));
    static_cast<void>(harness.waitFor(server, 1));

    client.send(UdpSession::kServerPlayer, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Found you."));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"received 2 Found you."}));
}

// A client hears that the server ended its session, besides the server leaving.
TEST_F(UdpSessionTest, TellsAClientThatTheServerEndedTheSession) {
    const Peer server = harness.addServer({});
    const Peer client = harness.addClient({});
    static_cast<void>(harness.waitFor(server, 1));
    static_cast<void>(harness.waitFor(client, 1));

    server.disconnect(2);
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"left 1"}));
    EXPECT_EQ(takeNotices(harness.getSession(1)), (std::vector<std::string>{"closed The server at \"127.0.0.1:" + std::to_string(harness.getSession(0).getPort()) + "\" ended the session."}));
}

// A copy of a packet of the client, sent again from its address or from another one, delivers nothing and moves the server nowhere, and a packet whose counter someone changed to one that never arrived opens never and ends nothing.
TEST_F(UdpSessionTest, DropsCopiesAndChangedPackets) {
    const Peer server = harness.addServer({});
    Relay relay;
    startRelay(relay);
    const Peer client = harness.addClient({.port = relay.front->getPort()});
    static_cast<void>(harness.waitFor(server, 1));
    static_cast<void>(harness.waitFor(client, 1));

    relay.recording = true;
    client.send(UdpSession::kServerPlayer, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Once."));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"received 2 Once."}));
    relay.recording = false;
    ASSERT_FALSE(relay.recorded.empty());

    const int serverPort = harness.getSession(0).getPort();
    for (std::vector<std::uint8_t>& packet : relay.recorded) {
        relay.backs[0]->send("127.0.0.1", serverPort, packet);
        relay.backs[1]->send("127.0.0.1", serverPort, packet);
        packet[16] = static_cast<std::uint8_t>(packet[16] ^ 0x80U);
        relay.backs[1]->send("127.0.0.1", serverPort, packet);
    }

    EXPECT_TRUE(harness.settle(server).empty());
    relay.answers = {};
    server.send(2, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Still here."));
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"received 1 Still here."}));
    EXPECT_GT(relay.answers[0], 0);
    EXPECT_EQ(relay.answers[1], 0);
}

// A server that checks connect tokens takes a client with a token that its backend signed for it, and hands the app the data of the token.
TEST_F(UdpSessionTest, JoinsAClientWithAConnectTokenOfItsBackend) {
    const ConnectToken::KeyPair backend = ConnectToken::makeKeyPair();
    const Peer server = harness.addServer({.tokenKey = backend.publicKey, .serverName = "eu-1"});
    const Peer client = harness.addClient({.token = ConnectToken::sign(backend.secretKey, {.server = "eu-1", .expiresAt = getUnixTime() + 60, .data = PeerHarness::bytesOf("Account 7.")})});
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"joined 2"}));
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"joined 1"}));

    const std::span<const std::byte> data = harness.getSession(0).getTokenData(2);
    EXPECT_EQ(std::string(reinterpret_cast<const char*>(data.data()), data.size()), "Account 7.");
}

// A client without a token, or whose token expired, names another server, carries the signature of another key or joined before, hears why the server refused it.
TEST_F(UdpSessionTest, RefusesAClientWhoseTokenDoesNotLetItJoin) {
    const ConnectToken::KeyPair backend = ConnectToken::makeKeyPair();
    const Peer server = harness.addServer({.tokenKey = backend.publicKey, .serverName = "eu-1"});
    const std::int64_t later = getUnixTime() + 60;
    const std::vector<std::byte> used = ConnectToken::sign(backend.secretKey, {.server = "eu-1", .expiresAt = later, .data = {}});
    const Peer first = harness.addClient({.token = used});
    EXPECT_EQ(describe(harness.waitFor(first, 1)), (std::vector<std::string>{"joined 1"}));

    const std::vector<std::tuple<std::vector<std::byte>, std::string, std::string>> cases{
        {{}, "tokenRequired", "takes only players with a connect token of its backend. Hand the session the token in \"token\"."}, {ConnectToken::sign(backend.secretKey, {.server = "eu-1", .expiresAt = getUnixTime() - 10, .data = {}}), "tokenExpired", "refused the connect token, which expired. Ask the backend for a new one."}, {ConnectToken::sign(backend.secretKey, {.server = "us-1", .expiresAt = later, .data = {}}), "tokenInvalid", "refused the connect token, which the backend issued for another server."}, {ConnectToken::sign(ConnectToken::makeKeyPair().secretKey, {.server = "eu-1", .expiresAt = later, .data = {}}), "tokenInvalid", "refused the connect token, which does not carry the signature of its backend."}, {used, "tokenUsed", "refused the connect token, which a player joined with before. Ask the backend for a new one."},
    };
    for (const auto& [token, code, sentence] : cases) {
        const Peer client = harness.addClient({.token = token});
        EXPECT_EQ(waitForNotices(harness.getLastSession()), (std::vector<std::string>{"failed " + code + " " + describeServer() + " " + sentence}));
    }
}

// A client that knows the static key of its server reaches that server alone: a server with another key answers a handshake that does not open, and a server without one refuses it.
TEST_F(UdpSessionTest, ChecksTheServerByItsStaticKey) {
    const UdpSession::KeyPair keys = UdpSession::makeKeyPair();
    const Peer server = harness.addServer({.secretKey = keys.secretKey});
    const Peer client = harness.addClient({.serverKey = keys.publicKey});
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"joined 1"}));

    const Peer impostor = harness.addClient({.timeout = 0.5, .serverKey = UdpSession::makeKeyPair().publicKey});
    EXPECT_EQ(waitForNotices(harness.getLastSession()), (std::vector<std::string>{"failed serverMismatch " + describeServer() + " answered with keys that do not open under the key in \"serverKey\", so it is not the server that the key names."}));

    const Peer plain = harness.addServer({});
    const Peer expecting = harness.addClient({.serverKey = keys.publicKey});
    const std::string address = "The server at \"127.0.0.1:" + std::to_string(harness.getSession(3).getPort()) + "\"";
    EXPECT_EQ(waitForNotices(harness.getLastSession()), (std::vector<std::string>{"failed serverMismatch " + address + " has no static key, so the session cannot check it with the key in \"serverKey\"."}));
}

// A server takes the handshakes of one address at its rate and drops the rest, so of two clients of one address at a rate of one handshake each second, one joins and the other hears no answer.
TEST_F(UdpSessionTest, LimitsTheHandshakesOfEachAddress) {
    const Peer server = harness.addServer({.maxHandshakesPerSecond = 1.0});
    const Peer first = harness.addClient({.timeout = 0.5});
    const Peer second = harness.addClient({.timeout = 0.5});
    std::vector<std::string> notices;
    // clang-format off
    harness.stepUntil([&] {
        for (std::size_t index = 1; index <= 2; ++index) {
            std::vector<std::string> taken = takeNotices(harness.getSession(index));
            notices.insert(notices.end(), taken.begin(), taken.end());
        }
        return !notices.empty();
    });
    // clang-format on

    EXPECT_EQ(notices.size(), 1U);
    EXPECT_EQ(describe(harness.settle(server)), (std::vector<std::string>{"joined 2"}));
}

// A connection takes the packets of the other side at its rate and drops the rest before it opens them, so of a burst of messages that each fill a packet only a few arrive.
TEST_F(UdpSessionTest, LimitsThePacketsOfEachConnection) {
    const Peer server = harness.addServer({.maxPacketsPerSecond = 5.0});
    const Peer client = harness.addClient({});
    static_cast<void>(harness.waitFor(server, 1));
    static_cast<void>(harness.waitFor(client, 1));

    const std::vector<std::byte> message(1000, std::byte{1});
    for (int index = 0; index < 16; ++index) {
        client.send(UdpSession::kServerPlayer, Peer::Channel::Unreliable, message);
    }

    const std::vector<PeerHarness::Received> received = harness.settle(server);
    EXPECT_GE(received.size(), 1U);
    EXPECT_LE(received.size(), 8U);
}

// A server tells whoever asks over STUN the address and the port that it sees, never answers with more bytes than it received, so nobody turns it against another machine, and drops the requests of one address beyond its rate.
TEST_F(UdpSessionTest, TellsWhoeverAsksItsOwnAddress) {
    const Peer server = harness.addServer({.maxHandshakesPerSecond = 2.0});
    const int serverPort = harness.getSession(0).getPort();
    UdpSocket socket(harness.getJobs(), UdpSocket::Options{.host = "127.0.0.1"});
    std::vector<std::optional<NetworkEndpoint>> answers;
    const StunMessage::Transaction transaction = StunMessage::makeTransaction();
    // clang-format off
    std::ignore = socket.received.connect([&answers, &transaction](std::span<const std::uint8_t> bytes, std::string_view, int) {
        answers.push_back(StunMessage::readAnswer(std::as_bytes(bytes), transaction));
    });
    harness.addPump([&socket] { socket.pump(); });
    // clang-format on
    harness.stepUntil([&socket] { return socket.getState() == UdpSocket::State::Open; });

    core::ByteWriter writer;
    StunMessage::writeRequest(writer, transaction);
    const std::span<const std::byte> written = writer.getBytes();
    const std::span<const std::uint8_t> request(reinterpret_cast<const std::uint8_t*>(written.data()), written.size());

    // The request without an attribute is a valid one of STUN, whose header names no bytes after it.
    std::vector<std::uint8_t> bare(request.begin(), request.begin() + 20);
    bare[2] = 0;
    bare[3] = 0;
    socket.send("127.0.0.1", serverPort, bare);
    EXPECT_TRUE(harness.settle(server).empty());
    EXPECT_TRUE(answers.empty());

    for (int index = 0; index < 16; ++index) {
        socket.send("127.0.0.1", serverPort, request);
    }

    EXPECT_TRUE(harness.settle(server).empty());
    ASSERT_GE(answers.size(), 1U);
    EXPECT_LE(answers.size(), 8U);
    EXPECT_EQ(answers.front(), NetworkEndpoint::parse("127.0.0.1:" + std::to_string(socket.getPort())));
}

TEST_F(UdpSessionTest, RefusesOptionsOutOfTheirRanges) {
    core::JobSystem& jobs = harness.getJobs();
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Client, .port = 7777})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Client, .host = "127.0.0.1", .port = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Member})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .port = 65536})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .maxMessageSize = UdpSession::kMaxMessageSize + 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .maxConnections = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .timeout = 0.0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .resumeWindow = -1.0})), std::invalid_argument);

    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .maxPacketsPerSecond = 0.0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .tokenKey = ConnectToken::Key{}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Server, .token = std::vector<std::byte>(1)})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Client, .host = "127.0.0.1", .port = 7777, .secretKey = UdpSession::Key{}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(UdpSession::create(jobs, {.role = Peer::Role::Client, .host = "127.0.0.1", .port = 7777, .token = std::vector<std::byte>(ConnectToken::kMaxSize + 1)})), std::invalid_argument);

    const std::shared_ptr<UdpSession> session = UdpSession::create(jobs, {.role = Peer::Role::Server, .host = "127.0.0.1"});
    const Peer peer = session->addPeer();
    EXPECT_THROW(static_cast<void>(session->addPeer()), std::logic_error);
}

} // namespace haylen::net
