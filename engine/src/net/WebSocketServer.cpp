#include "haylen/net/WebSocketServer.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerEvents.hpp"
#include "net/WebSocketListener.hpp"
#include "net/WebSocketServerPeer.hpp"

namespace haylen::net {

std::shared_ptr<WebSocketServer> WebSocketServer::create(core::JobSystem& jobSystem, const Options& settings) {
    if (settings.host.empty()) {
        throw std::invalid_argument("A WebSocket server needs the address to listen on in \"host\", such as \"0.0.0.0\" for every network of the machine.");
    }

    if (settings.port < 0 || settings.port > 65535) {
        throw std::invalid_argument("A WebSocket server listens on a port from 0 to 65535, where 0 lets the system pick one.");
    }

    if (settings.maxMessageSize == 0 || settings.maxMessageSize > kMaxMessageSize) {
        throw std::invalid_argument("A WebSocket server needs a largest message between 1 and 2147483646 bytes.");
    }

    if (settings.maxConnections == 0) {
        throw std::invalid_argument("A WebSocket server needs room for at least one client in \"maxConnections\".");
    }

    if (!(settings.keepAlive >= 0.0F && settings.keepAlive < kMaxKeepAlive)) {
        throw std::invalid_argument(std::format("The \"keepAlive\" of a WebSocket server is a time in seconds below {}, or 0 for none.", static_cast<int>(kMaxKeepAlive)));
    }

    if (settings.certificateFile.empty() != settings.keyFile.empty()) {
        throw std::invalid_argument("A WebSocket server with TLS needs both \"certificateFile\" and \"keyFile\".");
    }

    return std::shared_ptr<WebSocketServer>(new WebSocketServer(jobSystem, settings));
}

WebSocketServer::WebSocketServer(core::JobSystem& jobSystem, const Options& value) : jobs(jobSystem), options(value), events(std::make_unique<PeerEvents>()) {}

WebSocketServer::~WebSocketServer() = default;

Peer WebSocketServer::addPeer() {
    if (provider) {
        throw std::logic_error("A WebSocket server holds one peer at a time, which it already has.");
    }

    listener = std::make_unique<WebSocketListener>(jobs, options, weak_from_this());
    nextPlayer = kServerPlayer + 1;
    provider = std::make_unique<WebSocketServerPeer>(shared_from_this());
    return Peer(provider->getClient());
}

int WebSocketServer::getPort() const noexcept {
    return listener ? listener->getPort() : 0;
}

bool WebSocketServer::hasEvents() const noexcept {
    return !events->empty();
}

void WebSocketServer::flush() {
    if (listener) {
        listener->flush();
    }
}

void WebSocketServer::detach() noexcept {
    listener.reset();
    clients.clear();
    events->clear();
}

std::uint32_t WebSocketServer::admit() noexcept {
    return nextPlayer++;
}

// The welcome comes first on the connection, so the client knows its ID before any message of the server.
void WebSocketServer::join(std::uint32_t player, std::string_view address) {
    listener->sendText(player, writeWelcome(player));
    clients.emplace(player, Client{});
    events->addJoin(player, address);
}

std::string WebSocketServer::writeWelcome(std::uint32_t player) const {
    return std::format(R"({{"player":{},"server":{},"maxMessageSize":{}}})", player, kServerPlayer, options.maxMessageSize);
}

// A client that breaks the form of the messages loses its connection, with the code of a message too large or of a broken protocol.
void WebSocketServer::hear(std::uint32_t player, std::span<const std::byte> message, bool binary) {
    if (!binary) {
        drop(player, 1003, "A peer sends binary messages alone.");
        return;
    }

    MessageFraming::Message read;
    try {
        read = MessageFraming::readPacket(message, options.maxMessageSize);
    } catch (const MessageFraming::Error& error) {
        const bool tooLarge = error.getProblem() == MessageFraming::Error::Problem::Size;
        drop(player, tooLarge ? 1009 : 1002, tooLarge ? "The message is too large." : "The message names no channel.");
        return;
    }

    clients.at(player).receivedBytes += read.data.size();
    events->add(Peer::EventKind::Received, player, read.channel, read.data);
}

void WebSocketServer::leave(std::uint32_t player) {
    clients.erase(player);
    events->add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
}

void WebSocketServer::drop(std::uint32_t player, int code, std::string_view reason) {
    listener->close(player, code, reason);
    leave(player);
}

WebSocketServer::Client& WebSocketServer::getClient(std::uint32_t player) {
    const auto found = clients.find(player);
    if (found == clients.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", kServerPlayer, player));
    }

    return found->second;
}

void WebSocketServer::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    Client& client = getClient(player);
    if (data.size() > options.maxMessageSize) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), options.maxMessageSize, core::EnumNames<Peer::Channel>::name(channel)));
    }

    if (PeerBacklog::isFull(listener->getWaitingBytes(player))) {
        PeerBacklog::report(player);
        drop(player, 1008, PeerBacklog::kReason);
        return;
    }

    // A send may find the connection broken, which ends the client at once, so nothing of the client is touched after it.
    client.sentBytes += data.size();
    packet.clear();
    MessageFraming::writePacket(packet, channel, data);
    listener->sendBinary(player, packet);
}

void WebSocketServer::receive(HaylenSink sink) {
    events->read(sink);
}

// A WebSocket measures no round trip of its own and loses nothing, since it sends again what the network lost.
Peer::Stats WebSocketServer::getStats(std::uint32_t player) {
    const Client& client = getClient(player);
    return Peer::Stats{.roundTrip = 0.0, .loss = 0.0F, .sentBytes = client.sentBytes, .receivedBytes = client.receivedBytes};
}

void WebSocketServer::disconnect(std::uint32_t player) {
    static_cast<void>(getClient(player));
    drop(player, 1000, "The server disconnected the player.");
}

// The connections end before the peer goes, so the clients hear that the server closed and nothing of them reaches the server.
void WebSocketServer::remove() noexcept {
    listener.reset();
    clients.clear();
    events->clear();
    provider.reset();
}

} // namespace haylen::net
