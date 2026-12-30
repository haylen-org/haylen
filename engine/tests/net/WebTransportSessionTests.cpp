#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportConnectionProvider.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"
#include "net/PeerContractTest.hpp"
#include "net/SessionGreeting.hpp"

namespace haylen::net {

class WebTransportSessionTest : public ::testing::Test {
  public:
    // The WebTransport client of a platform and the server it reaches as one double that carries their bytes in memory. The server is a peer of the player 1 that reads and writes the form of `MessageFraming`, and it welcomes a client that greets it as the player that the test gave its connection. Each step hands the connections the events that waited for them, in their order.
    class Transports final : public platform::WebTransportsProvider {
      public:
        using EventKind = platform::WebTransportsClient::EventKind;

        // The streams that every connection of the double opens, by the order it opens them in.
        static constexpr std::int64_t kOrderedStream = 1;
        static constexpr std::int64_t kUnorderedStream = 2;
        static constexpr std::uint32_t kServerPlayer = 1;

        Transports() : server(std::make_unique<ServerPeer>(*this)) {}

        [[nodiscard]] platform::WebTransportConnectionClient open(const platform::WebTransportsClient::Request& request, HaylenCallback events) override {
            url = request.url;
            serverCertificateHashes.clear();
            for (const HaylenString& hash : request.serverCertificateHashes) {
                serverCertificateHashes.emplace_back(core::ContractValues::fromC(hash));
            }

            const int id = nextId++;
            auto connection = std::make_unique<Connection>(*this, id, events);
            const platform::WebTransportConnectionClient client = connection->getClient();
            connections.emplace(id, std::move(connection));
            if (refusing) {
                post({.to = id, .kind = EventKind::Failed, .code = "failed", .message = "The server refused the session."});
                post({.to = id, .kind = EventKind::Closed});
                return client;
            }

            post({.to = id, .kind = EventKind::Opened, .maxDatagramSize = datagramSize});
            return client;
        }

        // Delivers what waited, while what the deliveries post waits for the next step.
        void step() {
            std::vector<Pending> delivering;
            std::swap(delivering, pending);
            for (const Pending& event : delivering) {
                if (const auto found = connections.find(event.to); found != connections.end()) {
                    found->second->report({.kind = event.kind, .stream = event.stream, .bidirectional = event.bidirectional, .data = event.data, .maxDatagramSize = event.maxDatagramSize, .code = event.code, .message = event.message});
                }
            }
        }

        // The server takes the greeting of the last connection as the one of the player, which it welcomes back or as a new one.
        void accept(std::uint32_t player, bool returned = false) {
            Link& link = links[nextId - 1];
            link.player = player;
            link.returned = returned;
        }

        // The greetings that the clients sent, in their order.
        [[nodiscard]] const std::vector<std::string>& getGreetings() const noexcept {
            return greetings;
        }

        [[nodiscard]] Peer getServer() noexcept {
            return Peer(server->getClient());
        }

        // Writes bytes from the server to the last connection as they are, such as bytes that the framing refuses.
        void sendRaw(std::int64_t stream, std::vector<std::byte> data) {
            post({.to = nextId - 1, .kind = EventKind::Received, .stream = stream, .data = std::move(data)});
        }

        // Tells the last connection of an event of a stream, such as the end of one or one that the server opened.
        void sendStreamEvent(EventKind kind, std::int64_t stream) {
            post({.to = nextId - 1, .kind = kind, .stream = stream, .bidirectional = true});
        }

        // The server closes the last connection with its reason.
        void closeLast(std::string reason) {
            post({.to = nextId - 1, .kind = EventKind::Closed, .message = std::move(reason)});
        }

        void refuse(bool value = true) noexcept {
            refusing = value;
        }

        void setDatagramSize(std::uint32_t value) noexcept {
            datagramSize = value;
        }

        [[nodiscard]] const std::string& getUrl() const noexcept {
            return url;
        }

        [[nodiscard]] const std::vector<std::string>& getServerCertificateHashes() const noexcept {
            return serverCertificateHashes;
        }

        [[nodiscard]] bool isOpen() const noexcept {
            return !connections.empty();
        }

        // The streams that the connections gave up.
        [[nodiscard]] const std::vector<std::int64_t>& getResetStreams() const noexcept {
            return resetStreams;
        }

      private:
        struct Pending {
            int to = 0;
            EventKind kind = EventKind::Opened;
            std::int64_t stream = 0;
            bool bidirectional = false;
            std::vector<std::byte> data{};
            std::uint32_t maxDatagramSize = 0;
            std::string code{};
            std::string message{};
        };

        // What the server knows of one connection.
        struct Link {
            std::uint32_t player = 0;
            bool returned = false;
            int greeted = 0;
            MessageFraming::StreamReader ordered{WebTransportSession::kMaxReliableSize};
            MessageFraming::StreamReader unordered{WebTransportSession::kMaxReliableSize};
            std::uint64_t sentBytes = 0;
            std::uint64_t receivedBytes = 0;
        };

        // An event that the server received, with a copy of its bytes.
        struct Arrival {
            Peer::EventKind kind = Peer::EventKind::Received;
            std::uint32_t player = 0;
            Peer::Channel channel = Peer::Channel::ReliableOrdered;
            std::vector<std::byte> data{};
        };

        class Connection final : public platform::WebTransportConnectionProvider {
          public:
            Connection(Transports& owner, int value, HaylenCallback events) : transports(owner), id(value), listener(events) {}

            [[nodiscard]] std::int64_t openStream(const platform::WebTransportConnectionClient::StreamOptions&) override {
                return nextStream++;
            }

            void write(std::int64_t stream, std::span<const std::byte> data) override {
                transports.hear(id, stream, data);
            }

            void finishStream(std::int64_t) override {}

            void resetStream(std::int64_t stream, std::uint32_t) override {
                transports.resetStreams.push_back(stream);
            }

            void sendDatagram(std::span<const std::byte> data) override {
                transports.hearDatagram(id, data);
            }

            [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
                return 0;
            }

            void close(std::uint32_t, std::string_view) noexcept override {}

            // The server hears the session close, and the connection ends with this call.
            void release() noexcept override {
                transports.drop(id);
            }

            void report(const platform::WebTransportsClient::Event& event) const {
                const HaylenPlatformWebTransportsEvent item = platform::WebTransportsClient::Event::toC(event);
                listener.invoke(item.header);
            }

          private:
            Transports& transports;
            int id = 0;
            core::ContractCallback listener;
            std::int64_t nextStream = kOrderedStream;
        };

        // The peer of the server, which reaches every client that joined.
        class ServerPeer final : public PeerProvider {
          public:
            explicit ServerPeer(Transports& owner) noexcept : transports(owner) {}

            [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override {
                return kServerPlayer;
            }

            [[nodiscard]] PeerClient::Role getRole() noexcept override {
                return PeerClient::Role::Server;
            }

            [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override {
                return channel == PeerClient::Channel::Unreliable ? transports.datagramSize - MessageFraming::kPacketHeaderSize : WebTransportSession::kMaxReliableSize;
            }

            void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override {
                const auto [id, link] = transports.findLink(player);
                if (data.size() > getMaxMessageSize(channel)) {
                    throw Failure::makeError(Failure::Code::TooLarge, "The message is larger than its channel carries.");
                }

                std::vector<std::byte> framed;
                if (channel == PeerClient::Channel::Unreliable) {
                    MessageFraming::writePacket(framed, channel, data);
                } else {
                    MessageFraming::writeStream(framed, channel, data);
                }

                const EventKind kind = channel == PeerClient::Channel::Unreliable ? EventKind::Datagram : EventKind::Received;
                const std::int64_t stream = channel == PeerClient::Channel::ReliableOrdered ? kOrderedStream : kUnorderedStream;
                transports.post({.to = id, .kind = kind, .stream = stream, .data = std::move(framed)});
                link->sentBytes += data.size();
            }

            void receive(HaylenSink events) noexcept override {
                std::vector<Arrival> reading;
                std::swap(reading, transports.arrivals);
                for (const Arrival& arrival : reading) {
                    const HaylenNetPeerEvent item = PeerClient::Event::toC({.kind = arrival.kind, .player = arrival.player, .channel = arrival.channel, .data = arrival.data});
                    events.write(events.user, &item);
                }
            }

            [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override {
                const Link* link = transports.findLink(player).second;
                return {.roundTrip = 0.0, .loss = 0.0F, .sentBytes = link->sentBytes, .receivedBytes = link->receivedBytes};
            }

            // The client hears its session close with the reason of the server.
            void disconnect(std::uint32_t player) override {
                const int id = transports.findLink(player).first;
                transports.post({.to = id, .kind = EventKind::Closed, .message = "The server let the player go."});
                transports.links.erase(id);
                transports.arrivals.push_back({.kind = Peer::EventKind::Left, .player = player});
            }

            void release() noexcept override {
                for (const auto& [id, link] : transports.links) {
                    transports.post({.to = id, .kind = EventKind::Closed, .message = "The server stopped."});
                }

                transports.links.clear();
            }

          private:
            Transports& transports;
        };

        void post(Pending event) {
            pending.push_back(std::move(event));
        }

        [[nodiscard]] std::pair<int, Link*> findLink(std::uint32_t player) {
            for (auto& [id, link] : links) {
                if (link.player == player) {
                    return {id, &link};
                }
            }

            throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The server does not reach the player.");
        }

        // The server reads what a client wrote in the form of the framing.
        void hear(int id, std::int64_t stream, std::span<const std::byte> data) {
            const auto found = links.find(id);
            if (found == links.end()) {
                return;
            }

            Link& link = found->second;
            MessageFraming::StreamReader& reader = stream == kOrderedStream ? link.ordered : link.unordered;
            reader.append(data);
            MessageFraming::Message message;
            while (reader.next(message)) {
                if (stream == kOrderedStream && link.greeted < 2) {
                    greet(id, link, message);
                    continue;
                }

                arrive(link, message);
            }
        }

        // The first message of a client is its greeting, which the server answers with its welcome, and the second one tells that the client has its key.
        void greet(int id, Link& link, const MessageFraming::Message& message) {
            if (++link.greeted == 2) {
                return;
            }

            greetings.emplace_back(reinterpret_cast<const char*>(message.data.data()), message.data.size());
            arrivals.push_back({.kind = Peer::EventKind::Joined, .player = link.player});
            const std::string welcome = SessionGreeting::write(SessionGreeting::Welcome{.player = link.player, .server = kServerPlayer, .maxMessageSize = WebTransportSession::kMaxReliableSize, .key = "k" + std::to_string(id), .returned = link.returned});
            std::vector<std::byte> framed;
            MessageFraming::writeStream(framed, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(welcome.data(), welcome.size())));
            post({.to = id, .kind = EventKind::Received, .stream = kOrderedStream, .data = std::move(framed)});
        }

        void hearDatagram(int id, std::span<const std::byte> data) {
            if (const auto found = links.find(id); found != links.end()) {
                arrive(found->second, MessageFraming::readPacket(data, datagramSize - MessageFraming::kPacketHeaderSize));
            }
        }

        void arrive(Link& link, const MessageFraming::Message& message) {
            link.receivedBytes += message.data.size();
            arrivals.push_back({.kind = Peer::EventKind::Received, .player = link.player, .channel = message.channel, .data = {message.data.begin(), message.data.end()}});
        }

        void drop(int id) {
            if (const auto found = links.find(id); found != links.end()) {
                arrivals.push_back({.kind = Peer::EventKind::Left, .player = found->second.player});
                links.erase(found);
            }

            connections.erase(id);
        }

        std::map<int, std::unique_ptr<Connection>> connections;
        std::map<int, Link> links;
        std::vector<Pending> pending;
        std::vector<Arrival> arrivals;
        std::vector<std::string> greetings;
        std::unique_ptr<ServerPeer> server;
        std::string url;
        std::vector<std::string> serverCertificateHashes;
        std::vector<std::int64_t> resetStreams;
        std::uint32_t datagramSize = 1200;
        int nextId = 1;
        bool refusing = false;
    };

    // The server of the double with clients whose sessions connect to it.
    class Harness final : public PeerHarness {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "WebTransportSession";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            std::vector<Peer> peers;
            peers.push_back(transports->getServer());
            for (std::uint32_t player = 2; player < clients + 2; ++player) {
                const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports->getClient(), {.url = "https://server.example.com/match"});
                peers.push_back(session->addPeer());
                transports->accept(player);
            }

            return peers;
        }

        void step() override {
            transports->step();
        }

      private:
        std::unique_ptr<Transports> transports = std::make_unique<Transports>();
    };

    [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness>();
    }

  protected:
    // The events that the session handed the app, the text of a failure behind its code.
    [[nodiscard]] static std::vector<std::pair<WebTransportSession::EventKind, std::string>> readEvents(WebTransportSession& session) {
        std::vector<std::pair<WebTransportSession::EventKind, std::string>> events;
        // clang-format off
        session.receive([&events](const WebTransportSession::Event& event) {
            const std::string code = event.kind == WebTransportSession::EventKind::Failed ? std::string(core::EnumNames<Failure::Code>::name(event.code)) + " " : "";
            events.emplace_back(event.kind, code + std::string(event.message));
        });
        // clang-format on
        return events;
    }

    // The kinds of the events that the peer received.
    [[nodiscard]] static std::vector<Peer::EventKind> readPeer(const Peer& peer) {
        std::vector<Peer::EventKind> kinds;
        peer.receive([&kinds](const Peer::Event& event) { kinds.push_back(event.kind); });
        return kinds;
    }

    // A session of the player 2 whose connection opened.
    [[nodiscard]] std::pair<std::shared_ptr<WebTransportSession>, Peer> open() {
        const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com/match"});
        Peer peer = session->addPeer();
        transports.accept(2);
        transports.step();
        transports.step();
        EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Joined});
        return {session, std::move(peer)};
    }

    // A WebSocket server on this machine for the fallback of a session, whose sockets each step polls and pumps on the event loop of one job system.
    class Fallback final {
      public:
        [[nodiscard]] std::string getUrl() const {
            return "ws://127.0.0.1:" + std::to_string(server->getPort());
        }

        [[nodiscard]] std::shared_ptr<WebSocket> connect(const std::string& url) {
            sockets.push_back(std::make_shared<WebSocket>(jobs, url));
            return sockets.back();
        }

        // Steps until the condition holds, and fails the test once the bound runs out.
        void stepUntil(const std::function<bool()>& done) {
            for (int index = 0; index < kMaxSteps && !done(); ++index) {
                std::ignore = jobs.poll(kPollBudget);
                for (const std::shared_ptr<WebSocket>& socket : sockets) {
                    socket->pump();
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }

            EXPECT_TRUE(done());
        }

        [[nodiscard]] WebSocketServer& getServer() noexcept {
            return *server;
        }

      private:
        static constexpr int kMaxSteps = 5000;
        static constexpr std::chrono::milliseconds kPollBudget{5};

        core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
        std::shared_ptr<WebSocketServer> server = WebSocketServer::create(jobs, {.host = "127.0.0.1", .port = 0, .maxMessageSize = 4096});
        std::vector<std::shared_ptr<WebSocket>> sockets;
    };

    Transports transports;
};

INSTANTIATE_TEST_SUITE_P(WebTransportSession, PeerContractTest, ::testing::Values(&WebTransportSessionTest::makeHarness));

TEST_F(WebTransportSessionTest, IsUnsupportedWhereThePlatformHasNoWebTransport) {
    try {
        static_cast<void>(WebTransportSession::create(platform::WebTransportsClient(), {.url = "https://server.example.com"}));
        FAIL() << "A session without the service of the platform was made.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_EQ(std::string_view(error.what()), platform::WebTransportsClient::kAbsent);
    }
}

TEST_F(WebTransportSessionTest, FallsBackToTheWebSocketServerWhereThePlatformHasNoWebTransport) {
    Fallback fallback;
    const Peer server = fallback.getServer().addPeer();
    const auto connect = [&fallback](const std::string& url, const WebSocket::Reconnect&) { return fallback.connect(url); };
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(platform::WebTransportsClient(), {.url = "https://server.example.com/match", .fallbackUrl = fallback.getUrl()}, connect);

    const std::vector<std::pair<WebTransportSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0].first, WebTransportSession::EventKind::Fallback);
    EXPECT_NE(events[0].second.find("delivers every message once and in order"), std::string::npos) << events[0].second;

    const Peer client = session->addPeer();
    fallback.stepUntil([&client] { return client.getLocalPlayer() != 0; });
    EXPECT_EQ(client.getLocalPlayer(), 2U);

    const std::array<std::byte, 2> bytes{std::byte{4}, std::byte{2}};
    client.send(WebSocketServer::kServerPlayer, Peer::Channel::Unreliable, bytes);
    std::vector<std::byte> received;
    // clang-format off
    fallback.stepUntil([&server, &received] {
        server.receive([&received](const Peer::Event& event) {
            if (event.kind == Peer::EventKind::Received && event.channel == Peer::Channel::Unreliable) {
                received.assign(event.data.begin(), event.data.end());
            }
        });
        return !received.empty();
    });
    // clang-format on
    EXPECT_EQ(received, std::vector<std::byte>(bytes.begin(), bytes.end()));
    EXPECT_THROW(static_cast<void>(session->addPeer()), std::logic_error);
}

TEST_F(WebTransportSessionTest, HandsTheAppTheCloseOfTheWebSocketServerOfItsFallback) {
    Fallback fallback;
    const Peer server = fallback.getServer().addPeer();
    const auto connect = [&fallback](const std::string& url, const WebSocket::Reconnect&) { return fallback.connect(url); };
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(platform::WebTransportsClient(), {.url = "https://server.example.com/match", .fallbackUrl = fallback.getUrl()}, connect);
    const Peer client = session->addPeer();
    fallback.stepUntil([&client] { return client.getLocalPlayer() != 0; });
    std::ignore = readEvents(*session);

    server.disconnect(client.getLocalPlayer());
    std::vector<std::pair<WebTransportSession::EventKind, std::string>> events;
    // clang-format off
    fallback.stepUntil([&session, &events] {
        for (std::pair<WebTransportSession::EventKind, std::string>& event : readEvents(*session)) {
            events.push_back(std::move(event));
        }

        return !events.empty();
    });
    // clang-format on
    EXPECT_EQ(events, (std::vector<std::pair<WebTransportSession::EventKind, std::string>>{{WebTransportSession::EventKind::Closed, "The server disconnected the player."}}));
    EXPECT_EQ(readPeer(client), (std::vector<Peer::EventKind>{Peer::EventKind::Joined, Peer::EventKind::Left}));
}

TEST_F(WebTransportSessionTest, HandsThePlatformTheAddressAndTheHashesOfTheCertificates) {
    const std::string hash(64, 'a');
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports.getClient(), {.url = "https://localhost:4433/match", .serverCertificateHashes = {hash}});
    const Peer peer = session->addPeer();
    EXPECT_EQ(transports.getUrl(), "https://localhost:4433/match");
    EXPECT_EQ(transports.getServerCertificateHashes(), std::vector<std::string>{hash});

    EXPECT_THROW(static_cast<void>(WebTransportSession::create(transports.getClient(), {.url = "wss://server.example.com"})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com/match?name=a b"})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com", .serverCertificateHashes = {"ab"}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com", .serverCertificateHashes = {std::string(64, 'g')}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com", .reconnect = {.enabled = true, .jitter = 2.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com", .fallbackUrl = "https://server.example.com"})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(session->addPeer()), std::logic_error);
}

// A session that reconnects waits, greets the server with the key of its last welcome and is the same player again.
TEST_F(WebTransportSessionTest, ComesBackAsTheSamePlayerAfterALostConnection) {
    using Kind = WebTransportSession::EventKind;
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com/match", .reconnect = {.enabled = true, .initialDelay = 1.0F, .jitter = 0.0F}});
    const Peer peer = session->addPeer();
    EXPECT_EQ(peer.getLocalPlayer(), 0U);
    transports.accept(2);
    transports.step();
    transports.step();
    session->pump(10.0);
    EXPECT_EQ(peer.getLocalPlayer(), 2U);

    transports.closeLast("The network went away.");
    transports.step();
    EXPECT_EQ(readPeer(peer), (std::vector<Peer::EventKind>{Peer::EventKind::Joined, Peer::EventKind::Left}));
    EXPECT_EQ(readEvents(*session), (std::vector<std::pair<Kind, std::string>>{{Kind::Reconnecting, "The network went away."}}));
    EXPECT_THROW(peer.send(Transports::kServerPlayer, Peer::Channel::ReliableOrdered, std::vector<std::byte>(1)), core::ContractError);
    session->pump(10.9);
    EXPECT_FALSE(transports.isOpen());

    // An attempt that fails is no news for the peer, and the next one waits twice as long.
    transports.refuse(true);
    session->pump(11.0);
    transports.step();
    EXPECT_EQ(readEvents(*session).size(), 1U);
    EXPECT_TRUE(readPeer(peer).empty());
    transports.refuse(false);
    session->pump(12.9);
    EXPECT_FALSE(transports.isOpen());
    session->pump(13.0);
    transports.accept(2, true);
    transports.step();
    transports.step();
    EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Joined});
    EXPECT_EQ(peer.getLocalPlayer(), 2U);
    EXPECT_EQ(transports.getGreetings(), (std::vector<std::string>{"{}", R"({"key":"k1","player":2})"}));
    EXPECT_NO_THROW(peer.send(Transports::kServerPlayer, Peer::Channel::ReliableUnordered, std::vector<std::byte>(1)));

    // A session that the app ends does not come back.
    peer.disconnect(Transports::kServerPlayer);
    session->pump(100.0);
    EXPECT_FALSE(transports.isOpen());
}

// A session that waited to come back and gave up tells its peer once more that the server left.
TEST_F(WebTransportSessionTest, TellsThePeerOfASessionThatGivesUpThatItsServerIsGone) {
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com/match", .reconnect = {.enabled = true, .initialDelay = 1.0F, .jitter = 0.0F, .maxAttempts = 1}});
    const Peer peer = session->addPeer();
    transports.accept(2);
    transports.step();
    transports.step();
    session->pump(10.0);
    transports.closeLast("The network went away.");
    transports.step();
    EXPECT_EQ(PeerHarness::fatesAt(peer), (std::vector<std::string>{"joined", "mayReturn"}));

    transports.refuse(true);
    session->pump(11.0);
    transports.step();
    EXPECT_EQ(PeerHarness::fatesAt(peer), std::vector<std::string>{"left"});
}

// Each stream and each datagram travels alone, so a message may overtake the welcome: the one of the other stream waits for it and the datagram is lost.
TEST_F(WebTransportSessionTest, KeepsAMessageThatOvertakesTheWelcome) {
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com/match"});
    const Peer peer = session->addPeer();
    transports.accept(2);
    const Peer server = transports.getServer();
    server.send(2, Peer::Channel::ReliableUnordered, std::vector<std::byte>(3));
    server.send(2, Peer::Channel::Unreliable, std::vector<std::byte>(3));
    transports.step();
    EXPECT_TRUE(readPeer(peer).empty());
    transports.step();
    EXPECT_EQ(readPeer(peer), (std::vector<Peer::EventKind>{Peer::EventKind::Joined, Peer::EventKind::Received}));
}

TEST_F(WebTransportSessionTest, HandsTheAppTheFailureOfTheSession) {
    transports.refuse();
    const std::shared_ptr<WebTransportSession> session = WebTransportSession::create(transports.getClient(), {.url = "https://server.example.com"});
    const Peer peer = session->addPeer();
    transports.step();

    const std::vector<std::pair<WebTransportSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[0], std::make_pair(WebTransportSession::EventKind::Failed, std::string("failed The server refused the session.")));
    EXPECT_EQ(events[1].first, WebTransportSession::EventKind::Closed);
    EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Left});
    EXPECT_FALSE(transports.isOpen());
}

TEST_F(WebTransportSessionTest, HandsTheAppTheReasonOfTheServerThatClosedTheSession) {
    const auto [session, peer] = open();
    transports.closeLast("The match ended.");
    transports.step();

    EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Left});
    const std::vector<std::pair<WebTransportSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0], std::make_pair(WebTransportSession::EventKind::Closed, std::string("The match ended.")));
    EXPECT_FALSE(transports.isOpen());
}

// The peer of a script goes only as the Lua state closes, after the platform let go of its connections.
TEST_F(WebTransportSessionTest, LetsTheConnectionGoBeforeItsPeer) {
    const auto [session, peer] = open();
    session->detach();
    EXPECT_FALSE(transports.isOpen());
    EXPECT_TRUE(readPeer(peer).empty());
}

TEST_F(WebTransportSessionTest, EndsTheSessionOnBytesThatTheFramingRefuses) {
    const auto [session, peer] = open();
    transports.sendRaw(Transports::kOrderedStream, {std::byte{0x01}, std::byte{0x09}, std::byte{0x41}});
    transports.step();

    EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Left});
    const std::vector<std::pair<WebTransportSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0], std::make_pair(WebTransportSession::EventKind::Failed, std::string("badData The connection carried a message that is damaged or was not made by this version of Haylen.")));
    EXPECT_FALSE(transports.isOpen());
}

TEST_F(WebTransportSessionTest, GivesUpTheStreamsThatTheServerOpensAndEndsWithItsOwn) {
    const auto [session, peer] = open();
    transports.sendStreamEvent(Transports::EventKind::StreamOpened, 7);
    transports.step();
    EXPECT_EQ(transports.getResetStreams(), std::vector<std::int64_t>{7});
    EXPECT_TRUE(readPeer(peer).empty());

    transports.sendStreamEvent(Transports::EventKind::Finished, Transports::kUnorderedStream);
    transports.step();
    EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Left});
    const std::vector<std::pair<WebTransportSession::EventKind, std::string>> events = readEvents(*session);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0], std::make_pair(WebTransportSession::EventKind::Failed, std::string("failed The server ended a stream of the WebTransport session.")));
    EXPECT_FALSE(transports.isOpen());
}

TEST_F(WebTransportSessionTest, SendsAnUnreliableMessageInOneDatagramAndRefusesOneThatDoesNotFit) {
    transports.setDatagramSize(100);
    const auto [session, peer] = open();
    EXPECT_EQ(peer.getMaxMessageSize(Peer::Channel::Unreliable), 99U);
    const std::vector<std::byte> fitting(99, std::byte{1});
    EXPECT_NO_THROW(peer.send(Transports::kServerPlayer, Peer::Channel::Unreliable, fitting));

    const std::vector<std::byte> larger(100, std::byte{1});
    try {
        peer.send(Transports::kServerPlayer, Peer::Channel::Unreliable, larger);
        FAIL() << "A message larger than a datagram was sent.";
    } catch (const core::ContractError& error) {
        EXPECT_NE(std::string_view(error.what()).find("Send it on a reliable channel."), std::string_view::npos) << error.what();
    }

    EXPECT_NO_THROW(peer.send(Transports::kServerPlayer, Peer::Channel::ReliableOrdered, larger));
}

// Each side measures the room of its own datagrams, so a server whose path carries more than the one of the client keeps its player.
TEST_F(WebTransportSessionTest, ReceivesAnUnreliableMessageLargerThanTheOnesItSends) {
    transports.setDatagramSize(100);
    const auto [session, peer] = open();
    transports.setDatagramSize(200);
    const Peer server = transports.getServer();
    server.send(2, Peer::Channel::Unreliable, std::vector<std::byte>(150, std::byte{1}));
    transports.step();
    EXPECT_EQ(readPeer(peer), std::vector<Peer::EventKind>{Peer::EventKind::Received});
    EXPECT_TRUE(readEvents(*session).empty());
}

} // namespace haylen::net
