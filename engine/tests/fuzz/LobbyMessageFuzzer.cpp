#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <span>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/Lobby.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/net/LobbyServer.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "net/LobbyProtocol.hpp"

namespace haylen::net {

// Reads the messages that a fuzzer makes, the way a lobby server reads what any player sends and a player what a server and the other members send.
class LobbyMessageFuzzer final {
  public:
    // The player of the second network is in a lobby and holds a peer that reaches another member, so every message of a server has something to act on.
    LobbyMessageFuzzer() {
        server->addPeer(players->addPeer(Peer::Role::Server));
        senders = {players->addPeer(Peer::Role::Client), players->addPeer(Peer::Role::Client), hosts->addPeer(Peer::Role::Server)};
        connection = LobbyConnection::create(hosts->addPeer(Peer::Role::Client), {});
        lobby = Lobby::host(connection->getMatchmaker(), {});
        advance();
        answer({.kind = LobbyProtocol::Kind::Entered, .place = 1, .member = 1, .count = 4, .text = "room", .code = "CODE22"});
        answer({.kind = LobbyProtocol::Kind::OwnerChanged, .place = 1, .member = 1});
        advance();
        peer.emplace(connection->getTransport().open(Peer::Role::Member, core::Variant::fromMap({{"lobby", core::Variant::fromString("room")}})));
        answer({.kind = LobbyProtocol::Kind::PeerOpened, .place = 1, .member = 1, .station = 1});
        answer({.kind = LobbyProtocol::Kind::PeerOpened, .place = 1, .member = 2, .station = 2});
        advance();
    }

    // Each message of the input starts with a byte that tells its size and who sends it.
    void run(std::span<const std::byte> bytes) {
        while (!bytes.empty()) {
            const auto head = static_cast<std::uint8_t>(bytes.front());
            bytes = bytes.subspan(1);
            const std::size_t size = std::min<std::size_t>(head >> 2U, bytes.size());
            send(std::min<std::size_t>(head & 3U, senders.size() - 1), bytes.first(size));
            bytes = bytes.subspan(size);
            advance();
        }
    }

  private:
    static constexpr double kStep = 1.0;

    void answer(const LobbyProtocol::Message& message) {
        core::ByteWriter writer;
        LobbyProtocol::write(writer, message);
        send(2, writer.getBytes());
    }

    // A sender whose connection ended for what it sent before sends nothing more.
    void send(std::size_t sender, std::span<const std::byte> bytes) {
        if (reached.at(sender) != 0) {
            senders.at(sender)->send(reached.at(sender), Peer::Channel::ReliableOrdered, bytes);
        }
    }

    // A server never holds more players or members than those that reached it, whatever they sent.
    void advance() {
        time += kStep;
        players->advance(kStep);
        hosts->advance(kStep);
        for (std::size_t index = 0; index < senders.size(); ++index) {
            senders.at(index)->receive([this, index](const Peer::Event& event) { reached.at(index) = event.kind == Peer::EventKind::Left ? 0 : event.player; });
        }

        static_cast<void>(server->update(time));
        static_cast<void>(connection->update(time));
        lobby->receive([](const Lobby::Event&) {});
        if (peer) {
            peer->receive([](const Peer::Event&) {});
        }

        const LobbyServer::Stats stats = server->getStats();
        if (stats.players > 2 || stats.lobbies > stats.members || stats.members > stats.players * LobbyServer::Options().maxLobbiesPerPlayer) {
            std::abort();
        }
    }

    std::shared_ptr<LocalNetwork> players = LocalNetwork::create({});
    std::shared_ptr<LocalNetwork> hosts = LocalNetwork::create({});
    std::shared_ptr<LobbyServer> server = LobbyServer::create({});
    std::array<std::optional<Peer>, 3> senders;
    std::array<std::uint32_t, 3> reached{};
    std::shared_ptr<LobbyConnection> connection;
    std::shared_ptr<Lobby> lobby;
    std::optional<Peer> peer;
    double time = 0.0;
};

} // namespace haylen::net

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::net::LobbyMessageFuzzer fuzzer;
    fuzzer.run(std::as_bytes(std::span(data, size)));
    return 0;
}
