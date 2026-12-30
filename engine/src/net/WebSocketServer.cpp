#include "haylen/net/WebSocketServer.hpp"

#include <chrono>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MessageFraming.hpp"
#include "net/CertificateFiles.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerEvents.hpp"
#include "net/SessionGreeting.hpp"
#include "net/SessionPlayers.hpp"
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

    if (!std::isfinite(settings.resumeWindow) || settings.resumeWindow < 0.0) {
        throw std::invalid_argument("A WebSocket server needs a window to resume of 0 seconds or more, where 0 lets no player come back.");
    }

    if (settings.certificateFile.empty() != settings.keyFile.empty()) {
        throw std::invalid_argument("A WebSocket server with TLS needs both \"certificateFile\" and \"keyFile\".");
    }

    return std::shared_ptr<WebSocketServer>(new WebSocketServer(jobSystem, settings));
}

WebSocketServer::WebSocketServer(core::JobSystem& jobSystem, const Options& value) : jobs(jobSystem), options(value), events(std::make_unique<PeerEvents>()), players(std::make_unique<SessionPlayers>(value.resumeWindow, value.maxConnections)) {}

WebSocketServer::~WebSocketServer() = default;

Peer WebSocketServer::addPeer() {
    if (provider) {
        throw std::logic_error("A WebSocket server holds one peer at a time, which it already has.");
    }

    if (!options.certificateFile.empty()) {
        CertificateFiles::check(options.certificateFile, options.keyFile);
    }

    listener = std::make_unique<WebSocketListener>(jobs, options, weak_from_this());
    players->clear();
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
    connections.clear();
    clients.clear();
    events->clear();
}

double WebSocketServer::getSeconds() const {
    return options.clock ? options.clock() : std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void WebSocketServer::pump() {
    if (!listener) {
        return;
    }

    const double now = getSeconds();
    for (const std::uint32_t player : players->expire(now)) {
        events->addLeave(player, false);
    }

    for (auto entry = connections.begin(); entry != connections.end();) {
        const auto current = entry++;
        if (current->second.player == 0 && current->second.deadline <= now) {
            drop(current->first, 1002, "The client did not greet the server in time.");
        }
    }
}

std::uint32_t WebSocketServer::open(std::string_view address) {
    const std::uint32_t connection = nextConnection++;
    connections.emplace(connection, Connection{.address = std::string(address), .deadline = getSeconds() + kJoinTime});
    return connection;
}

void WebSocketServer::hear(std::uint32_t connection, std::span<const std::byte> message, bool binary) {
    const Connection& entry = connections.at(connection);
    if (binary && entry.ready) {
        hearMessage(entry.player, message);
        return;
    }

    if (binary || entry.ready) {
        drop(connection, 1003, "A client greets the server with text and sends binary messages alone after it.");
        return;
    }

    hearGreeting(connection, std::string_view(reinterpret_cast<const char*>(message.data()), message.size()));
}

void WebSocketServer::hearGreeting(std::uint32_t connection, std::string_view text) {
    Connection& entry = connections.at(connection);
    if (entry.player != 0) {
        entry.ready = true;
        players->confirm(entry.player);
        return;
    }

    try {
        join(connection, text);
    } catch (const std::invalid_argument&) {
        drop(connection, 1002, "The greeting of the client is damaged.");
    }
}

// A client that proves with its key that it was a player takes its place back, also from a connection of it that the server still held, since the client notices a loss before the server does. Any other client is a new player.
void WebSocketServer::join(std::uint32_t connection, std::string_view text) {
    if (text.size() > SessionGreeting::kMaxSize) {
        throw std::invalid_argument("The greeting is too large.");
    }

    const SessionGreeting::Hello hello = SessionGreeting::readHello(text);
    const bool returned = players->canReturn(hello.player, hello.key, getSeconds());
    const std::uint32_t player = returned ? hello.player : players->add();
    if (const auto held = clients.find(player); held != clients.end()) {
        drop(held->second.connection, 1000, "The player came back over another connection.", true);
    }

    Connection& entry = connections.at(connection);
    entry.player = player;
    clients.emplace(player, Client{.connection = connection});
    events->addJoin(player, entry.address, returned);
    listener->sendText(connection, SessionGreeting::write(SessionGreeting::Welcome{.player = player, .server = kServerPlayer, .maxMessageSize = options.maxMessageSize, .key = players->renew(player), .returned = returned}));
}

// A client that breaks the form of the messages loses its connection, with the code of a message too large or of a broken protocol.
void WebSocketServer::hearMessage(std::uint32_t player, std::span<const std::byte> message) {
    Client& client = clients.at(player);
    MessageFraming::Message read;
    try {
        read = MessageFraming::readPacket(message, options.maxMessageSize);
    } catch (const MessageFraming::Error& error) {
        const bool tooLarge = error.getProblem() == MessageFraming::Error::Problem::Size;
        drop(client.connection, tooLarge ? 1009 : 1002, tooLarge ? "The message is too large." : "The message names no channel.");
        return;
    }

    client.receivedBytes += read.data.size();
    events->add(Peer::EventKind::Received, player, read.channel, read.data);
}

// A connection that ended without a close was lost, while a client that closed it, such as a page that the person left, does not come back.
void WebSocketServer::end(std::uint32_t connection, int code, std::string_view reason) {
    const bool lost = code == kAbnormalClosure;
    if (const std::uint32_t player = connections.at(connection).player; lost && player != 0) {
        core::Log::info("The player {} lost its connection to the WebSocket server. {}", player, reason.empty() ? "Its app, its network or a proxy between them cut it." : reason);
    }

    leave(connection, lost);
}

void WebSocketServer::leave(std::uint32_t connection, bool lost) {
    const std::uint32_t player = connections.at(connection).player;
    connections.erase(connection);
    if (player == 0) {
        return;
    }

    std::optional<std::uint32_t> gone;
    if (lost) {
        gone = players->lose(player, getSeconds());
    } else {
        players->remove(player);
    }

    clients.erase(player);
    events->addLeave(player, lost && options.resumeWindow > 0.0);
    if (gone) {
        events->addLeave(*gone, false);
    }
}

void WebSocketServer::drop(std::uint32_t connection, int code, std::string_view reason, bool lost) {
    listener->close(connection, code, reason);
    leave(connection, lost);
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

    if (PeerBacklog::isFull(listener->getWaitingBytes(client.connection))) {
        PeerBacklog::report(player);
        drop(client.connection, 1008, PeerBacklog::kReason, true);
        return;
    }

    // A send may find the connection broken, which ends the client at once, so nothing of the client is touched after it.
    client.sentBytes += data.size();
    packet.clear();
    MessageFraming::writePacket(packet, channel, data);
    listener->sendBinary(client.connection, packet);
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
    drop(getClient(player).connection, 1000, "The server disconnected the player.");
}

// The connections end before the peer goes, so the clients hear that the server closed and nothing of them reaches the server.
void WebSocketServer::remove() noexcept {
    listener.reset();
    connections.clear();
    clients.clear();
    players->clear();
    events->clear();
    provider.reset();
}

} // namespace haylen::net
