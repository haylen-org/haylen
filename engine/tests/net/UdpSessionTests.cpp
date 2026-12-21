#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/UdpSession.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/PeerContractTest.hpp"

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
            stepExcept(nullptr);
        }

        // Steps every session but the skipped one, whose app holds its frames, such as an app in the background.
        void stepExcept(const UdpSession* skipped) {
            std::ignore = jobs.poll(kPollBudget);
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            for (const std::shared_ptr<UdpSession>& session : sessions) {
                if (session.get() != skipped) {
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
            options.host = "127.0.0.1";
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
    // A relay between a client and the server, which forwards the packets of the client from one of two sockets, so the server sees the address of the client change, as a phone that moves from Wi-Fi to mobile data shows.
    struct Relay {
        std::unique_ptr<UdpSocket> front;
        std::array<std::unique_ptr<UdpSocket>, 2> backs;
        std::size_t current = 0;
        std::string clientHost;
        int clientPort = 0;
    };

    [[nodiscard]] static std::vector<std::string> describe(const std::vector<PeerHarness::Received>& events) {
        std::vector<std::string> lines;
        for (const PeerHarness::Received& event : events) {
            lines.push_back(std::string(core::EnumNames<Peer::EventKind>::name(event.kind)) + " " + std::to_string(event.player) + (event.data.empty() ? "" : " " + event.data));
        }

        return lines;
    }

    [[nodiscard]] static std::vector<std::string> takeNotices(UdpSession& session) {
        std::vector<std::string> notices;
        session.receive([&notices](const UdpSession::Event& event) { notices.push_back(std::string(core::EnumNames<UdpSession::EventKind>::name(event.kind)) + " " + std::string(event.text)); });
        return notices;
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
            relay.backs[relay.current]->send("127.0.0.1", serverPort, bytes);
        });
        for (std::unique_ptr<UdpSocket>& back : relay.backs) {
            std::ignore = back->received.connect([&relay](std::span<const std::uint8_t> bytes, std::string_view, int) {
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
    const Peer server = harness.addServer({.timeout = 0.2, .resumeWindow = 5.0});
    const Peer client = harness.addClient({.timeout = 0.2, .resumeWindow = 5.0});
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"joined 2"}));
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"joined 1"}));

    std::vector<PeerHarness::Received> serverEvents;
    for (int index = 0; index < PeerHarness::kMaxSteps && serverEvents.empty(); ++index) {
        harness.stepExcept(&harness.getSession(1));
        PeerHarness::take(server, serverEvents);
    }

    EXPECT_EQ(describe(serverEvents), (std::vector<std::string>{"left 2"}));
    EXPECT_EQ(describe(harness.waitFor(client, 2)), (std::vector<std::string>{"left 1", "joined 1"}));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"joined 2"}));
    EXPECT_EQ(client.getLocalPlayer(), 2U);

    client.send(UdpSession::kServerPlayer, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("Back."));
    EXPECT_EQ(describe(harness.waitFor(server, 1)), (std::vector<std::string>{"received 2 Back."}));
}

// A client keeps its connection when its packets start to come from another address, and the server answers it there.
TEST_F(UdpSessionTest, FollowsAClientThatChangesItsAddress) {
    const Peer server = harness.addServer({});
    Relay relay;
    startRelay(relay);
    const Peer client = harness.addClient({.port = relay.front->getPort()});
    (void)harness.waitFor(server, 1);
    (void)harness.waitFor(client, 1);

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
    const Peer server = harness.addServer({.maxClients = 1});
    const Peer first = harness.addClient({});
    (void)harness.waitFor(first, 1);

    const Peer second = harness.addClient({});
    UdpSession& session = harness.getSession(2);
    std::vector<std::string> notices;
    // clang-format off
    harness.stepUntil([&] {
        std::vector<std::string> taken = takeNotices(session);
        notices.insert(notices.end(), taken.begin(), taken.end());
        return !notices.empty();
    });
    // clang-format on

    EXPECT_EQ(notices, (std::vector<std::string>{"failed The server at \"127.0.0.1:" + std::to_string(harness.getSession(0).getPort()) + "\" holds as many players as it takes."}));
    EXPECT_TRUE(harness.settle(second).empty());
    EXPECT_EQ(second.getLocalPlayer(), 0U);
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

    EXPECT_EQ(notices, (std::vector<std::string>{"failed No server of a session answered at \"127.0.0.1:" + std::to_string(silent.getPort()) + "\" within 0.3 seconds."}));
    std::vector<PeerHarness::Received> events;
    PeerHarness::take(client, events);
    EXPECT_TRUE(events.empty());
}

// A client hears that the server ended its session, besides the server leaving.
TEST_F(UdpSessionTest, TellsAClientThatTheServerEndedTheSession) {
    const Peer server = harness.addServer({});
    const Peer client = harness.addClient({});
    (void)harness.waitFor(server, 1);
    (void)harness.waitFor(client, 1);

    server.disconnect(2);
    EXPECT_EQ(describe(harness.waitFor(client, 1)), (std::vector<std::string>{"left 1"}));
    EXPECT_EQ(takeNotices(harness.getSession(1)), (std::vector<std::string>{"closed The server at \"127.0.0.1:" + std::to_string(harness.getSession(0).getPort()) + "\" ended the session."}));
}

TEST_F(UdpSessionTest, RefusesOptionsOutOfTheirRanges) {
    core::JobSystem& jobs = harness.getJobs();
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Client, .port = 7777}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Client, .host = "127.0.0.1", .port = 0}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Member}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Server, .port = 65536}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Server, .maxMessageSize = UdpSession::kMaxMessageSize + 1}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Server, .maxClients = 0}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Server, .timeout = 0.0}), std::invalid_argument);
    EXPECT_THROW((void)UdpSession::create(jobs, {.role = Peer::Role::Server, .resumeWindow = -1.0}), std::invalid_argument);

    const std::shared_ptr<UdpSession> session = UdpSession::create(jobs, {.role = Peer::Role::Server, .host = "127.0.0.1"});
    const Peer peer = session->addPeer();
    EXPECT_THROW((void)session->addPeer(), std::logic_error);
}

} // namespace haylen::net
