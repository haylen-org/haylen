#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "net/NetworkAddress.hpp"
#include "net/quic/Http3Connection.hpp"
#include "net/quic/QuicConnection.hpp"
#include "net/quic/QuicTls.hpp"

namespace haylen::net {

// A client and a server of one session whose packets the test carries in memory, so it also decides their order.
class Http3ConnectionTest : public ::testing::Test {
  protected:
    // One side of the session, which writes what it hears down and keeps the bytes of each stream together.
    class Side final : public Http3Connection::Listener {
      public:
        void sessionOpened() override {
            events.emplace_back("opened");
        }

        void streamOpened(std::int64_t stream, bool bidirectional) override {
            opened.push_back(stream);
            events.emplace_back(bidirectional ? "bidirectional" : "unidirectional");
        }

        void streamData(std::int64_t stream, std::span<const std::byte> data) override {
            received[stream].append(reinterpret_cast<const char*>(data.data()), data.size());
        }

        void streamFinished(std::int64_t stream) override {
            finished.push_back(stream);
        }

        void streamReset(std::int64_t, std::uint32_t code) override {
            events.push_back("reset " + std::to_string(code));
        }

        void streamStopped(std::int64_t, std::uint32_t code) override {
            events.push_back("stopped " + std::to_string(code));
        }

        void sessionDatagram(std::span<const std::byte> data) override {
            datagrams.emplace_back(reinterpret_cast<const char*>(data.data()), data.size());
        }

        void sessionClosed(std::uint32_t code, std::string_view reason) override {
            events.push_back("closed " + std::to_string(code) + " " + std::string(reason));
        }

        void sessionFailed(std::string_view reason) override {
            events.push_back("failed " + std::string(reason));
        }

        std::unique_ptr<Http3Connection> http;
        std::vector<std::vector<std::byte>> packets;
        std::vector<std::string> events;
        std::vector<std::int64_t> opened;
        std::vector<std::int64_t> finished;
        std::map<std::int64_t, std::string> received;
        std::vector<std::string> datagrams;
    };

    // The server has one connection, so the packets need no route.
    class Routes final : public QuicConnection::Routes {
      public:
        void addRoute(std::span<const std::uint8_t>, QuicConnection&) override {}
        void removeRoute(std::span<const std::uint8_t>) override {}
    };

    void SetUp() override {
        const std::optional<NetworkAddress> loopback = NetworkAddress::parse("127.0.0.1");
        ASSERT_TRUE(loopback.has_value());
        address = *loopback;
        serverTls = QuicTls::makeDevelopmentServer();
        const std::vector<std::string> hashes{serverTls->getCertificateHash()};
        clientTls = QuicTls::makeClient(hashes);
        client.http = Http3Connection::connect(*clientTls, "localhost", address, kServerPort, {.authority = "localhost:4433", .path = "/match", .headers = {{.name = "x-room", .value = "7"}}}, client);
    }

    [[nodiscard]] static std::span<const std::byte> toBytes(std::string_view text) {
        return std::as_bytes(std::span(text));
    }

    static void flush(Side& side) {
        // clang-format off
        side.http->getQuic().flush([&side](std::string_view, int, std::span<const std::byte> packet) {
            side.packets.emplace_back(packet.begin(), packet.end());
        });
        // clang-format on
    }

    void carryToServer(const std::vector<std::vector<std::byte>>& packets) {
        for (const std::vector<std::byte>& packet : packets) {
            if (server.http) {
                server.http->getQuic().receive(address, kClientPort, packet);
            } else {
                server.http = Http3Connection::accept(*serverTls, address, kClientPort, packet, server, routes);
            }
        }
    }

    void carryToClient(const std::vector<std::vector<std::byte>>& packets) {
        for (const std::vector<std::byte>& packet : packets) {
            client.http->getQuic().receive(address, kServerPort, packet);
        }
    }

    // Carries the packets that each side wrote to the other one.
    void step() {
        flush(client);
        carryToServer(std::exchange(client.packets, {}));
        if (server.http) {
            flush(server);
            carryToClient(std::exchange(server.packets, {}));
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    // Steps until the condition holds, and fails the test once the bound runs out.
    void stepUntil(const std::function<bool()>& done) {
        for (int index = 0; index < kMaxSteps && !done(); ++index) {
            step();
        }

        ASSERT_TRUE(done());
    }

    void open() {
        stepUntil([this] { return !client.events.empty() && !server.events.empty(); });
        ASSERT_EQ(client.events, std::vector<std::string>{"opened"});
        ASSERT_EQ(server.events, std::vector<std::string>{"opened"});
        client.events.clear();
        server.events.clear();
    }

    static constexpr int kServerPort = 4433;
    static constexpr int kClientPort = 50000;
    static constexpr int kMaxSteps = 5000;

    NetworkAddress address;
    Routes routes;
    std::unique_ptr<QuicTls> serverTls;
    std::unique_ptr<QuicTls> clientTls;
    Side client;
    Side server;
};

TEST_F(Http3ConnectionTest, CarriesTheStreamsThatEitherSideOpens) {
    ASSERT_NO_FATAL_FAILURE(open());
    const std::int64_t question = client.http->openStream(true);
    const std::int64_t news = server.http->openStream(false);
    ASSERT_GE(question, 0);
    ASSERT_GE(news, 0);
    client.http->write(question, toBytes("Which room?"));
    client.http->finish(question);
    server.http->write(news, toBytes("The match starts."));
    server.http->finish(news);
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return !server.finished.empty() && !client.finished.empty(); }));
    EXPECT_EQ(server.events, std::vector<std::string>{"bidirectional"});
    EXPECT_EQ(server.received[question], "Which room?");
    EXPECT_EQ(client.events, std::vector<std::string>{"unidirectional"});
    EXPECT_EQ(client.received[news], "The match starts.");

    server.http->write(question, toBytes("Room 7."));
    server.http->finish(question);
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return client.finished.size() == 2; }));
    EXPECT_EQ(client.received[question], "Room 7.");
}

TEST_F(Http3ConnectionTest, CarriesADatagramWhole) {
    ASSERT_NO_FATAL_FAILURE(open());
    client.http->writeDatagram(toBytes("Move left."));
    server.http->writeDatagram(toBytes("State."));
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return !server.datagrams.empty() && !client.datagrams.empty(); }));
    EXPECT_EQ(server.datagrams, std::vector<std::string>{"Move left."});
    EXPECT_EQ(client.datagrams, std::vector<std::string>{"State."});
}

// A packet that the network lost goes out again with the bytes it held, whatever the stream wrote and whatever the other side acknowledged since then.
TEST_F(Http3ConnectionTest, CarriesALongStreamWholeOverANetworkThatLosesPackets) {
    ASSERT_NO_FATAL_FAILURE(open());
    std::string message(600000, '\0');
    for (std::size_t index = 0; index < message.size(); ++index) {
        message[index] = static_cast<char>('a' + (index / 7 + index / 5003) % 26);
    }

    const std::int64_t stream = client.http->openStream(false);
    std::size_t written = 0;
    std::size_t carried = 0;
    for (int index = 0; index < kMaxSteps * 4 && server.finished.empty(); ++index) {
        if (written < message.size()) {
            const std::string_view piece = std::string_view(message).substr(written, 7001);
            client.http->write(stream, toBytes(piece));
            written += piece.size();
            if (written == message.size()) {
                client.http->finish(stream);
            }
        }

        flush(client);
        std::erase_if(client.packets, [&carried](const std::vector<std::byte>&) { return ++carried % 9 == 0; });
        carryToServer(std::exchange(client.packets, {}));
        flush(server);
        carryToClient(std::exchange(server.packets, {}));
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    ASSERT_FALSE(server.finished.empty());
    EXPECT_TRUE(server.received[stream] == message);
}

TEST_F(Http3ConnectionTest, CarriesADatagramWhileALongStreamStillWrites) {
    ASSERT_NO_FATAL_FAILURE(open());
    const std::int64_t stream = client.http->openStream(false);
    client.http->write(stream, toBytes(std::string(900000, 'a')));
    client.http->finish(stream);
    client.http->writeDatagram(toBytes("Move left."));
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return !server.datagrams.empty(); }));
    EXPECT_TRUE(server.finished.empty());
}

// Without a sign of life both sides would end the session of players who have nothing to say.
TEST_F(Http3ConnectionTest, AsksForASignOfLifeOnceBothSidesFellSilent) {
    ASSERT_NO_FATAL_FAILURE(open());

    // The last packets of the opening leave first.
    for (int index = 0; index < 100; ++index) {
        step();
    }

    flush(client);
    ASSERT_TRUE(client.packets.empty());
    client.http->getQuic().setKeepAlive(0.05F);
    for (int index = 0; index < kMaxSteps && client.packets.empty(); ++index) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        flush(client);
    }

    EXPECT_FALSE(client.packets.empty());
}

// Anyone may send a server a packet that looks like the first one of a client, so one that starts no handshake leaves nothing behind.
TEST_F(Http3ConnectionTest, StartsNoConnectionForADamagedFirstPacket) {
    flush(client);
    ASSERT_FALSE(client.packets.empty());
    std::vector<std::byte> damaged = client.packets.front();
    damaged.back() ^= std::byte{1};
    EXPECT_EQ(Http3Connection::accept(*serverTls, address, kClientPort, damaged, server, routes), nullptr);
    EXPECT_TRUE(server.events.empty());
}

// The other side allows a bounded number of streams at once and makes room as they end, so a session that lasts opens any number of them.
TEST_F(Http3ConnectionTest, OpensStreamsForAsLongAsTheSessionLasts) {
    constexpr std::size_t kStreams = QuicConnection::kMaxStreams * 2;
    ASSERT_NO_FATAL_FAILURE(open());
    std::size_t written = 0;
    // clang-format off
    const auto write = [&] {
        while (written < kStreams) {
            const std::int64_t stream = client.http->openStream(false);
            if (stream < 0) {
                break;
            }

            client.http->write(stream, toBytes("A message."));
            client.http->finish(stream);
            ++written;
        }

        return server.finished.size() == kStreams;
    };
    // clang-format on
    ASSERT_NO_FATAL_FAILURE(stepUntil(write));
    EXPECT_EQ(server.opened.size(), kStreams);
    EXPECT_TRUE(std::ranges::all_of(server.received, [](const auto& entry) { return entry.second == "A message."; }));
}

TEST_F(Http3ConnectionTest, TellsTheOtherSideTheCodeOfAStreamThatOneGivesUp) {
    ASSERT_NO_FATAL_FAILURE(open());
    const std::int64_t stream = client.http->openStream(true);
    client.http->write(stream, toBytes("Hello."));
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return !server.received.empty(); }));
    server.http->reset(stream, 77);
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return client.events.size() == 2; }));
    std::ranges::sort(client.events);
    EXPECT_EQ(client.events, (std::vector<std::string>{"reset 77", "stopped 77"}));
    EXPECT_NO_THROW(client.http->write(stream, toBytes("Dropped.")));
}

// The network may deliver the first bytes of a stream before the answer that opens the session, and the client then holds them until it opens.
TEST_F(Http3ConnectionTest, HoldsTheStreamsThatArriveBeforeTheSession) {
    for (int index = 0; index < kMaxSteps && server.events.empty(); ++index) {
        flush(client);
        carryToServer(std::exchange(client.packets, {}));
        if (server.http && server.events.empty()) {
            flush(server);
            carryToClient(std::exchange(server.packets, {}));
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    ASSERT_EQ(server.events, std::vector<std::string>{"opened"});
    flush(server);
    const std::vector<std::vector<std::byte>> answer = std::exchange(server.packets, {});
    const std::int64_t stream = server.http->openStream(true);
    server.http->write(stream, toBytes("The match starts."));
    server.http->finish(stream);
    flush(server);
    carryToClient(std::exchange(server.packets, {}));
    EXPECT_TRUE(client.events.empty());

    carryToClient(answer);
    EXPECT_EQ(client.events, (std::vector<std::string>{"opened", "bidirectional"}));
    EXPECT_EQ(client.received[stream], "The match starts.");
    EXPECT_EQ(client.finished, std::vector<std::int64_t>{stream});
}

TEST_F(Http3ConnectionTest, ClosesWithTheCodeAndTheReasonOfTheSideThatEndsIt) {
    ASSERT_NO_FATAL_FAILURE(open());
    server.http->close(9, "The match ended.");
    ASSERT_NO_FATAL_FAILURE(stepUntil([this] { return !client.events.empty(); }));
    EXPECT_EQ(client.events, std::vector<std::string>{"closed 9 The match ended."});
    EXPECT_TRUE(server.events.empty());
}

// The side that ends the session waits for the other one to end it too, such as a server that holds the seat of a player until then, and it may keep its connection open meanwhile.
TEST_F(Http3ConnectionTest, EndsItsConnectionOnceTheOtherSideEndedTheSession) {
    ASSERT_NO_FATAL_FAILURE(open());
    server.http->close(9, "The match ended.");
    flush(server);
    ASSERT_GE(server.packets.size(), 2U);
    server.packets.pop_back();
    carryToClient(std::exchange(server.packets, {}));
    ASSERT_EQ(client.events, std::vector<std::string>{"closed 9 The match ended."});
    flush(client);
    EXPECT_FALSE(client.packets.empty());
    EXPECT_TRUE(client.http->getQuic().isClosed());
}

} // namespace haylen::net
