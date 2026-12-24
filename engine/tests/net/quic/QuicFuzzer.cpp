#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <set>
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

// Hands what a fuzzer makes to the connections of WebTransport the way a hostile network and a hostile player do. The first byte of an input picks who writes the rest: anyone, whose packets no key protects, a client that never asked for a session, or either side of an open session, whose packets are whole and whose streams and datagrams hold anything.
class QuicFuzzer final {
  public:
    QuicFuzzer() : serverTls(QuicTls::makeDevelopmentServer()) {
        const std::vector<std::string> hashes{serverTls->getCertificateHash()};
        clientTls = QuicTls::makeClient(hashes);
    }

    void run(std::span<const std::byte> input) {
        if (input.empty()) {
            return;
        }

        const std::uint8_t mode = std::to_integer<std::uint8_t>(input.front()) % 4;
        const std::span<const std::byte> bytes = input.subspan(1);
        switch (mode) {
        case 0:
            readPackets(bytes);
            return;
        case 1:
            readClientWithoutSession(bytes);
            return;
        default:
            readSession(bytes, mode == 2);
            return;
        }
    }

  private:
    // The owner of a session, which hears nothing of a stream that no one opened and nothing at all once the session ended.
    class Side final : public Http3Connection::Listener {
      public:
        void sessionOpened() override {
            expect(!opened);
            opened = true;
        }

        void streamOpened(std::int64_t stream, bool) override {
            expect(opened);
            expect(streams.insert(stream).second);
        }

        void streamData(std::int64_t stream, std::span<const std::byte>) override {
            expect(streams.contains(stream));
        }

        void streamFinished(std::int64_t stream) override {
            expect(streams.contains(stream));
        }

        void streamReset(std::int64_t, std::uint32_t) override {
            expect(opened);
        }

        void streamStopped(std::int64_t, std::uint32_t) override {
            expect(opened);
        }

        void sessionDatagram(std::span<const std::byte>) override {
            expect(opened);
        }

        void sessionClosed(std::uint32_t, std::string_view) override {
            expect(opened);
            ended = true;
        }

        void sessionFailed(std::string_view) override {
            expect(true);
            ended = true;
        }

        bool opened = false;

      private:
        void expect(bool holds) const {
            if (ended || !holds) {
                std::abort();
            }
        }

        bool ended = false;
        std::set<std::int64_t> streams;
    };

    // The client that never speaks HTTP/3, which cares for nothing that it hears.
    class Mute final : public QuicConnection::Listener {
      public:
        void opened() override {}
        void streamData(std::int64_t, std::span<const std::byte>, bool) override {}
        void streamReset(std::int64_t, std::uint64_t) override {}
        void streamStopped(std::int64_t, std::uint64_t) override {}
        void streamClosed(std::int64_t) override {}
        void datagramReceived(std::span<const std::byte>) override {}
        void closed(std::string_view) override {}
    };

    class Routes final : public QuicConnection::Routes {
      public:
        void addRoute(std::span<const std::uint8_t>, QuicConnection&) override {}
        void removeRoute(std::span<const std::uint8_t>) override {}
    };

    using Packets = std::vector<std::vector<std::byte>>;

    static constexpr int kServerPort = 4433;
    static constexpr int kClientPort = 50000;
    // The rounds of packets that a handshake with the request of a session takes at most, with those in which both sides hold their packets back for a moment, as the pacing of QUIC does.
    static constexpr int kMaxRounds = 2000;
    static constexpr std::chrono::microseconds kPause{100};

    [[nodiscard]] std::unique_ptr<Http3Connection> connect(Side& side) const {
        return Http3Connection::connect(*clientTls, "localhost", address, kServerPort, {.authority = "localhost:4433", .path = "/match", .headers = {}}, side);
    }

    [[nodiscard]] static Packets flush(QuicConnection& connection) {
        Packets packets;
        // clang-format off
        connection.flush([&packets](std::string_view, int, std::span<const std::byte> packet) {
            packets.emplace_back(packet.begin(), packet.end());
        });
        // clang-format on
        return packets;
    }

    // Carries the packets that each side wrote to the other one, where the first one of a client starts the connection of the server, and answers whether there was one.
    [[nodiscard]] bool carry(QuicConnection& client, std::unique_ptr<Http3Connection>& server, Side& owner) {
        const Packets sent = flush(client);
        for (const std::vector<std::byte>& packet : sent) {
            if (server) {
                server->getQuic().receive(address, kClientPort, packet);
            } else {
                server = Http3Connection::accept(*serverTls, address, kClientPort, packet, owner, routes);
            }
        }

        if (!server) {
            return !sent.empty();
        }

        const Packets answered = flush(server->getQuic());
        for (const std::vector<std::byte>& packet : answered) {
            client.receive(address, kServerPort, packet);
        }

        return !sent.empty() || !answered.empty();
    }

    // Reads the input as packets of a client that a server does not know and of the server of a client that waits for its answer, and then changes the first packet of a true client by pairs of a place and a value.
    void readPackets(std::span<const std::byte> bytes) {
        Side unknown;
        const std::unique_ptr<Http3Connection> accepted = Http3Connection::accept(*serverTls, address, kClientPort, bytes, unknown, routes);
        if (accepted) {
            static_cast<void>(flush(accepted->getQuic()));
        }

        Side waiting;
        const std::unique_ptr<Http3Connection> client = connect(waiting);
        const Packets packets = flush(client->getQuic());
        client->getQuic().receive(address, kServerPort, bytes);
        std::vector<std::byte> first = packets.front();
        for (std::size_t index = 0; index + 2 < bytes.size(); index += 3) {
            const std::size_t place = std::to_integer<std::size_t>(bytes[index]) << 8U | std::to_integer<std::size_t>(bytes[index + 1]);
            first[place % first.size()] = bytes[index + 2];
        }

        Side owner;
        const std::unique_ptr<Http3Connection> server = Http3Connection::accept(*serverTls, address, kClientPort, first, owner, routes);
        if (server) {
            static_cast<void>(flush(server->getQuic()));
        }
    }

    void readClientWithoutSession(std::span<const std::byte> bytes) {
        Mute mute;
        Side owner;
        std::unique_ptr<Http3Connection> server;
        const std::unique_ptr<QuicConnection> client = QuicConnection::connect(*clientTls, "localhost", address, kServerPort, mute);
        for (int round = 0; round < kMaxRounds && !client->isOpen(); ++round) {
            if (!carry(*client, server, owner)) {
                std::this_thread::sleep_for(kPause);
            }
        }

        if (!client->isOpen()) {
            std::abort();
        }

        write(bytes, *client, {}, [&] { static_cast<void>(carry(*client, server, owner)); });
    }

    void readSession(std::span<const std::byte> bytes, bool clientWrites) {
        Side player;
        Side owner;
        std::unique_ptr<Http3Connection> server;
        const std::unique_ptr<Http3Connection> client = connect(player);
        for (int round = 0; round < kMaxRounds && (!player.opened || !owner.opened); ++round) {
            if (!carry(client->getQuic(), server, owner)) {
                std::this_thread::sleep_for(kPause);
            }
        }

        if (!player.opened || !owner.opened) {
            std::abort();
        }

        // The stream of the request, which carries the capsules of the session, and the control stream of the side that writes.
        QuicConnection& writer = clientWrites ? client->getQuic() : server->getQuic();
        write(bytes, writer, {0, clientWrites ? 2 : 3}, [&] { static_cast<void>(carry(client->getQuic(), server, owner)); });
    }

    // Each piece of the input starts with a byte that tells what to do and on which stream, and a byte with its size. A stream opens the first time that a piece names it.
    template <typename Carry> static void write(std::span<const std::byte> bytes, QuicConnection& writer, std::vector<std::int64_t> streams, Carry&& carry) {
        while (bytes.size() >= 2) {
            const auto head = std::to_integer<std::uint8_t>(bytes[0]);
            const std::size_t size = std::min(std::to_integer<std::size_t>(bytes[1]), bytes.size() - 2);
            const std::span<const std::byte> data = bytes.subspan(2, size);
            bytes = bytes.subspan(2 + size);
            if (head % 4 == 3) {
                writer.writeDatagram(data);
                carry();
                continue;
            }

            const std::size_t index = (head >> 2U) % 8;
            if (index >= streams.size()) {
                const std::int64_t opened = writer.openStream((head >> 5U) % 2 == 0);
                if (opened < 0) {
                    return;
                }

                streams.push_back(opened);
            }

            const std::int64_t stream = streams[std::min(index, streams.size() - 1)];
            if (head % 4 == 2) {
                writer.resetStream(stream, size);
            } else {
                writer.writeStream(stream, data, head % 4 == 1);
            }

            carry();
        }
    }

    NetworkAddress address = NetworkAddress::parse("127.0.0.1").value();
    std::unique_ptr<QuicTls> serverTls;
    std::unique_ptr<QuicTls> clientTls;
    Routes routes;
};

} // namespace haylen::net

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static haylen::net::QuicFuzzer fuzzer;
    fuzzer.run(std::as_bytes(std::span(data, size)));
    return 0;
}
