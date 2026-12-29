#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/net/WebTransportServer.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "haylen/net/WebTransportStream.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "net/NetworkAddress.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerContractTest.hpp"
#include "net/SessionGreeting.hpp"
#include "net/quic/QuicConnection.hpp"
#include "net/quic/QuicTls.hpp"
#include "net/quic/QuicWebTransports.hpp"

namespace haylen::net {

class WebTransportServerTest : public ::testing::Test {
  public:
    // A WebTransport server on this machine with clients whose sessions reach it over QUIC through the WebTransport client of the engine, all on the event loop of one job system, which each step polls before it pumps and flushes the server and the client, as the plugins do in a frame. The clients trust the certificate for development of the server through its hash.
    class Harness final : public PeerHarness {
      public:
        explicit Harness(std::uint32_t maxConnections = WebTransportServer::Options{}.maxConnections, WebTransportServer::Clock clock = {}) : server(WebTransportServer::create(jobs, makeOptions(maxConnections, std::move(clock)))) {
            transports.attach(jobs, {});
        }

        ~Harness() override {
            server->detach();
            transports.detach();
        }

        Harness(const Harness&) = delete;
        Harness& operator=(const Harness&) = delete;

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "WebTransportServer";
        }

        // Each client joins before the next one connects, so the server gives it the ID that it took.
        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(server->addPeer());
            stepUntil([this] { return server->getPort() != 0; });
            for (std::uint32_t player = WebTransportServer::kServerPlayer + 1; player < clients + 2; ++player) {
                peers.push_back(connect()->addPeer());
                stepUntil([&peers, player] { return isJoined(peers.front(), player); });
            }

            return peers;
        }

        void step() override {
            std::ignore = jobs.poll(kPollBudget);
            std::ignore = server->pump();
            std::ignore = transports.pump();
            server->flush();
            transports.flush();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // Makes the session of a client of the server, which trusts the certificate of the server unless the hashes name others.
        [[nodiscard]] std::shared_ptr<WebTransportSession> connect(std::vector<std::string> hashes = {}) {
            WebTransportSession::Options options;
            options.url = "https://127.0.0.1:" + std::to_string(server->getPort()) + "/match";
            options.serverCertificateHashes = hashes.empty() ? std::vector<std::string>{server->getCertificateHash()} : std::move(hashes);
            return WebTransportSession::create(transports.getClient(), std::move(options));
        }

        // Steps until the condition holds, and fails the test once the bound runs out.
        void stepUntil(const std::function<bool()>& done) {
            for (int index = 0; index < kMaxSteps && !done(); ++index) {
                step();
            }

            EXPECT_TRUE(done());
        }

        [[nodiscard]] WebTransportServer& getServer() noexcept {
            return *server;
        }

        [[nodiscard]] core::JobSystem& getJobs() noexcept {
            return jobs;
        }

        [[nodiscard]] platform::WebTransportsClient getTransports() noexcept {
            return transports.getClient();
        }

        // The server reaches a player once its session opened, so its statistics answer.
        [[nodiscard]] static bool isJoined(const Peer& server, std::uint32_t player) {
            try {
                std::ignore = server.getStats(player);
                return true;
            } catch (const core::ContractError&) {
                return false;
            }
        }

        [[nodiscard]] static WebTransportServer::Options makeOptions(std::uint32_t maxConnections, WebTransportServer::Clock clock = {}) {
            return {.host = "127.0.0.1", .port = 0, .maxConnections = maxConnections, .certificate = WebTransportServer::Certificate::Development, .clock = std::move(clock)};
        }

      private:
        static constexpr std::chrono::milliseconds kPollBudget{5};

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        QuicWebTransports transports;
        std::shared_ptr<WebTransportServer> server;
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // A client that sends its first datagram and hears nothing after.
    class SilentListener final : public QuicConnection::Listener {
      public:
        void opened() override {}
        void streamData(std::int64_t, std::span<const std::byte>, bool) override {}
        void streamReset(std::int64_t, std::uint64_t) override {}
        void streamStopped(std::int64_t, std::uint64_t) override {}
        void streamClosed(std::int64_t) override {}
        void datagramReceived(std::span<const std::byte>) override {}
        void closed(std::string_view) override {}
    };

    // The events that the session handed the app.
    [[nodiscard]] static std::vector<std::pair<WebTransportSession::EventKind, std::string>> readEvents(WebTransportSession& session) {
        std::vector<std::pair<WebTransportSession::EventKind, std::string>> events;
        session.receive([&events](const WebTransportSession::Event& event) { events.emplace_back(event.kind, std::string(event.message)); });
        return events;
    }

    // The steps that a client beyond the connections of a server gets to join, which a client within them takes far fewer of.
    static constexpr int kLateSteps = 300;

    Harness harness;
};

INSTANTIATE_TEST_SUITE_P(WebTransportServer, PeerContractTest, ::testing::Values(&WebTransportServerTest::makeHarness));

TEST_F(WebTransportServerTest, RefusesAClientThatTrustsAnotherCertificate) {
    const Peer server = harness.getServer().addPeer();
    harness.stepUntil([this] { return harness.getServer().getPort() != 0; });
    const std::shared_ptr<WebTransportSession> session = harness.connect({std::string(64, '0')});
    const Peer client = session->addPeer();

    std::vector<std::pair<WebTransportSession::EventKind, std::string>> events;
    // clang-format off
    harness.stepUntil([&events, &session] {
        for (auto& event : readEvents(*session)) {
            events.push_back(std::move(event));
        }
        return !events.empty() && events.back().first == WebTransportSession::EventKind::Closed;
    });
    // clang-format on
    ASSERT_GE(events.size(), 2U);
    EXPECT_EQ(events.front().first, WebTransportSession::EventKind::Failed);
    EXPECT_FALSE(harness.getServer().hasEvents());
}

// The system refuses every datagram to the address of every machine, as a phone refuses them while it changes its network, and QUIC sends them again instead of ending the session.
TEST_F(WebTransportServerTest, KeepsTheSessionOfAClientWhoseDatagramsTheSystemRefuses) {
    using Event = platform::WebTransportsClient::Event;
    std::vector<platform::WebTransportsClient::EventKind> heard;
    const HaylenCallback listener = core::ContractCallback::make<Event>([&heard](const Event& event) { heard.push_back(event.kind); });
    const platform::WebTransportConnectionClient connection = harness.getTransports().open({.url = "https://255.255.255.255:4433/match"}, listener);

    UdpSocket witness(harness.getJobs());
    bool refused = false;
    std::ignore = witness.failed.connect([&refused](const Failure&) { refused = true; });
    // clang-format off
    harness.stepUntil([&witness] {
        witness.pump();
        return witness.getState() == UdpSocket::State::Open;
    });
    witness.send("255.255.255.255", 4433, std::vector<std::uint8_t>{1});
    harness.stepUntil([&witness, &refused] {
        witness.pump();
        return refused;
    });
    // clang-format on
    for (int index = 0; index < PeerHarness::kSettleSteps; ++index) {
        harness.step();
    }

    EXPECT_TRUE(heard.empty());
    connection.release();
}

TEST_F(WebTransportServerTest, TellsAClientOfItsEndOnceWhenTheListenerOfTheFailureFails) {
    using Event = platform::WebTransportsClient::Event;
    using EventKind = platform::WebTransportsClient::EventKind;
    const Peer server = harness.getServer().addPeer();
    harness.stepUntil([this] { return harness.getServer().getPort() != 0; });

    std::vector<EventKind> heard;
    // clang-format off
    const HaylenCallback listener = core::ContractCallback::make<Event>([&heard](const Event& event) {
        heard.push_back(event.kind);
        if (event.kind == EventKind::Failed) {
            throw std::runtime_error("The listener fails.");
        }
    });
    // clang-format on
    const std::string url = "https://127.0.0.1:" + std::to_string(harness.getServer().getPort()) + "/match";
    const std::string hash(64, '0');
    const std::vector<HaylenString> hashes{core::ContractValues::toC(std::string_view(hash))};
    const platform::WebTransportConnectionClient connection = harness.getTransports().open({.url = url, .serverCertificateHashes = hashes}, listener);
    int failures = 0;
    for (int index = 0; index < PeerHarness::kMaxSteps && failures == 0; ++index) {
        try {
            harness.step();
        } catch (const std::runtime_error&) {
            ++failures;
        }
    }

    harness.step();
    EXPECT_EQ(failures, 1);
    EXPECT_EQ(heard, (std::vector<EventKind>{EventKind::Failed, EventKind::Closed}));
    connection.release();
}

TEST_F(WebTransportServerTest, TellsEachClientThatTheServerClosed) {
    std::vector<Peer> peers = harness.startSession(1);
    peers.erase(peers.begin());

    const std::vector<PeerHarness::Received> left = harness.waitFor(peers.front(), 1);
    ASSERT_EQ(left.size(), 1U);
    EXPECT_EQ(left[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(left[0].player, WebTransportServer::kServerPlayer);
}

TEST_F(WebTransportServerTest, LetsAClientBeyondItsConnectionsGo) {
    Harness limited(1);
    const std::vector<Peer> peers = limited.startServer(1);
    ASSERT_EQ(peers.size(), 2U);

    const std::shared_ptr<WebTransportSession> session = limited.connect();
    const Peer late = session->addPeer();
    for (int index = 0; index < kLateSteps; ++index) {
        limited.step();
    }

    EXPECT_TRUE(Harness::isJoined(peers.front(), 2));
    EXPECT_FALSE(Harness::isJoined(peers.front(), 3));
}

// First datagrams from strangers who never answer fill no more than half of the places of the server, so a player still joins, who confirms its address first.
TEST_F(WebTransportServerTest, LetsAPlayerJoinThroughAFloodOfFirstDatagrams) {
    static constexpr std::uint32_t kPlaces = 4;
    static constexpr int kStrangers = 12;
    double time = 0.0;
    Harness flooded(kPlaces, [&time] { return time; });
    const Peer server = flooded.getServer().addPeer();
    flooded.stepUntil([&flooded] { return flooded.getServer().getPort() != 0; });

    const std::optional<NetworkAddress> loopback = NetworkAddress::parse("127.0.0.1");
    ASSERT_TRUE(loopback.has_value());
    const std::vector<std::string> hashes{flooded.getServer().getCertificateHash()};
    const std::unique_ptr<QuicTls> tls = QuicTls::makeClient(hashes);
    UdpSocket socket(flooded.getJobs(), {.host = "127.0.0.1", .port = 0});
    // clang-format off
    flooded.stepUntil([&socket] {
        socket.pump();
        return socket.getState() == UdpSocket::State::Open;
    });
    for (int index = 0; index < kStrangers; ++index) {
        SilentListener listener;
        const std::unique_ptr<QuicConnection> stranger = QuicConnection::connect(*tls, "localhost", *loopback, flooded.getServer().getPort(), listener);
        stranger->flush([&socket](std::string_view host, int port, std::span<const std::byte> packet) {
            socket.send(host, port, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
        });
        flooded.step();
    }
    // clang-format on

    const Peer client = flooded.connect()->addPeer();
    flooded.stepUntil([&server] { return Harness::isJoined(server, 2); });
    socket.close();
}

// A stranger who opens a session and says nothing more holds the only place of the server until its time to join ran out.
TEST_F(WebTransportServerTest, LetsAClientGoThatNeverJoins) {
    double time = 0.0;
    Harness limited(1, [&time] { return time; });
    const Peer server = limited.getServer().addPeer();
    limited.stepUntil([&limited] { return limited.getServer().getPort() != 0; });
    const std::string url = "https://127.0.0.1:" + std::to_string(limited.getServer().getPort()) + "/match";
    const std::shared_ptr<WebTransport> stranger = WebTransport::connect(limited.getTransports(), url, {.serverCertificateHashes = {limited.getServer().getCertificateHash()}});
    // clang-format off
    const auto reaches = [&limited, &stranger](WebTransport::State state) {
        limited.stepUntil([&stranger, state] {
            stranger->pump();
            return stranger->getState() == state;
        });
    };
    // clang-format on
    reaches(WebTransport::State::Open);

    time = WebTransportServer::kJoinTime + 1.0;
    reaches(WebTransport::State::Closed);
    const Peer client = limited.connect()->addPeer();
    limited.stepUntil([&server] { return Harness::isJoined(server, 2); });
}

// The key of the last welcome brings a player back, also while the server still holds its lost connection, and a player that closed its session is gone.
TEST_F(WebTransportServerTest, GivesAPlayerItsPlaceBackForItsKeyAlone) {
    const Peer server = harness.getServer().addPeer();
    harness.stepUntil([this] { return harness.getServer().getPort() != 0; });
    const std::string url = "https://127.0.0.1:" + std::to_string(harness.getServer().getPort()) + "/match";

    // A client that speaks the form by hand: it greets the server on its first stream and reads the welcome.
    struct Client {
        std::shared_ptr<WebTransport> transport;
        std::shared_ptr<WebTransportStream> ordered;
        std::shared_ptr<WebTransportStream> unordered;
        MessageFraming::StreamReader reader{WebTransportServer::kMaxMessageSize};
        std::optional<SessionGreeting::Welcome> welcome;
    };
    // clang-format off
    const auto write = [](const Client& client, std::string_view text) {
        std::vector<std::byte> framed;
        MessageFraming::writeStream(framed, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(text.data(), text.size())));
        client.ordered->write(framed);
    };
    const auto greet = [this, &url, &write](const std::string& hello) {
        auto client = std::make_shared<Client>();
        client->transport = WebTransport::connect(harness.getTransports(), url, {.serverCertificateHashes = {harness.getServer().getCertificateHash()}});
        harness.stepUntil([&client] {
            client->transport->pump();
            return client->transport->getState() == WebTransport::State::Open;
        });
        client->ordered = client->transport->openStream(true);
        client->unordered = client->transport->openStream(true);
        client->ordered->received.connect([held = std::weak_ptr<Client>(client)](std::span<const std::byte> bytes) {
            const std::shared_ptr<Client> target = held.lock();
            MessageFraming::Message message;
            target->reader.append(bytes);
            if (!target->welcome && target->reader.next(message)) {
                target->welcome = SessionGreeting::readWelcome(std::string_view(reinterpret_cast<const char*>(message.data.data()), message.data.size()), WebTransportServer::kMaxMessageSize);
            }
        });
        write(*client, hello);
        harness.stepUntil([&client] {
            client->transport->pump();
            return client->welcome.has_value();
        });
        write(*client, SessionGreeting::kReady);
        return client;
    };
    const auto greetAs = [&greet](const SessionGreeting::Welcome& welcome) {
        return greet(SessionGreeting::write(SessionGreeting::Hello{.player = welcome.player, .key = welcome.key}));
    };
    // clang-format on

    const std::shared_ptr<Client> first = greet("{}");
    EXPECT_EQ(first->welcome->player, 2U);
    EXPECT_FALSE(first->welcome->returned);

    const std::shared_ptr<Client> second = greetAs(*first->welcome);
    EXPECT_EQ(second->welcome->player, 2U);
    EXPECT_TRUE(second->welcome->returned);
    EXPECT_NE(second->welcome->key, first->welcome->key);
    const std::vector<PeerHarness::Received> events = harness.waitFor(server, 3);
    ASSERT_EQ(events.size(), 3U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Joined);
    EXPECT_EQ(events[1].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[2].kind, Peer::EventKind::Joined);
    EXPECT_EQ(events[2].player, 2U);

    // The key of the first welcome ended with the return.
    static_cast<void>(harness.settle(server));
    const std::shared_ptr<Client> thief = greetAs(*first->welcome);
    EXPECT_EQ(thief->welcome->player, 3U);
    EXPECT_FALSE(thief->welcome->returned);

    second->transport->close();
    // clang-format off
    harness.stepUntil([&second, &server] {
        second->transport->pump();
        return !Harness::isJoined(server, 2);
    });
    // clang-format on
    EXPECT_FALSE(greetAs(*second->welcome)->welcome->returned);
}

TEST_F(WebTransportServerTest, LetsAClientGoThatTakesNoMessages) {
    const std::vector<Peer> peers = harness.startServer(1);
    const std::vector<std::byte> message(static_cast<std::size_t>(WebTransportServer::kMaxMessageSize));
    std::uint64_t sent = 0;
    while (Harness::isJoined(peers.front(), 2) && sent < 4 * PeerBacklog::kMaxBytes) {
        peers.front().send(2, Peer::Channel::ReliableOrdered, message);
        sent += message.size();
    }

    EXPECT_FALSE(Harness::isJoined(peers.front(), 2));
    EXPECT_GT(sent, PeerBacklog::kMaxBytes);
}

TEST_F(WebTransportServerTest, RefusesACertificateThatTheOptionsDoNotName) {
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    WebTransportServer::Options options = Harness::makeOptions(1);
    options.certificate = WebTransportServer::Certificate::Files;
    EXPECT_THROW(std::ignore = WebTransportServer::create(jobs, options), std::invalid_argument);

    options.certificate = WebTransportServer::Certificate::Development;
    options.certificateFile = "server.pem";
    options.keyFile = "server-key.pem";
    EXPECT_THROW(std::ignore = WebTransportServer::create(jobs, options), std::invalid_argument);

    options = Harness::makeOptions(0);
    EXPECT_THROW(std::ignore = WebTransportServer::create(jobs, options), std::invalid_argument);
}

TEST_F(WebTransportServerTest, ShowsACertificateForDevelopmentWhileItHoldsItsPeer) {
    EXPECT_TRUE(harness.getServer().getCertificateHash().empty());
    const Peer server = harness.getServer().addPeer();
    EXPECT_EQ(harness.getServer().getCertificateHash().size(), 64U);
}

} // namespace haylen::net
