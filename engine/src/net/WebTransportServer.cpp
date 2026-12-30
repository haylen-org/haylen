#include "haylen/net/WebTransportServer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "net/CertificateFiles.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerEvents.hpp"
#include "net/SessionGreeting.hpp"
#include "net/SessionPlayers.hpp"
#include "net/WebTransportListener.hpp"
#include "net/WebTransportServerPeer.hpp"

namespace haylen::net {

std::shared_ptr<WebTransportServer> WebTransportServer::create(core::JobSystem& jobSystem, const Options& settings) {
    if (settings.host.empty()) {
        throw std::invalid_argument("A WebTransport server needs the address to listen on in \"host\", such as \"0.0.0.0\" for every network of the machine.");
    }

    if (settings.port < 0 || settings.port > 65535) {
        throw std::invalid_argument("A WebTransport server listens on a port from 0 to 65535, where 0 lets the system pick one.");
    }

    if (settings.maxMessageSize == 0 || settings.maxMessageSize > kMaxMessageSize) {
        throw std::invalid_argument("A WebTransport server needs a largest message between 1 and 262144 bytes.");
    }

    if (settings.maxConnections == 0) {
        throw std::invalid_argument("A WebTransport server needs room for at least one client in \"maxConnections\".");
    }

    const bool namesFiles = !settings.certificateFile.empty() || !settings.keyFile.empty();
    if (settings.certificate == Certificate::Development && namesFiles) {
        throw std::invalid_argument("A WebTransport server shows either the certificate of \"certificateFile\" and \"keyFile\" or the certificate for development of \"certificate\", not both.");
    }

    if (settings.certificate == Certificate::Files && (settings.certificateFile.empty() || settings.keyFile.empty())) {
        throw std::invalid_argument("A WebTransport server needs a certificate. Name its PEM files in \"certificateFile\" and \"keyFile\", or set \"certificate\" to \"development\" for a certificate of this machine that clients trust through its hash.");
    }

    if (!std::isfinite(settings.resumeWindow) || settings.resumeWindow < 0.0) {
        throw std::invalid_argument("A WebTransport server needs a window to resume of 0 seconds or more, where 0 lets no player come back.");
    }

    WebTransport::checkKeepAlive(settings.keepAlive);
    return std::shared_ptr<WebTransportServer>(new WebTransportServer(jobSystem, settings));
}

WebTransportServer::WebTransportServer(core::JobSystem& jobSystem, const Options& value) : jobs(jobSystem), options(value), events(std::make_unique<PeerEvents>()), players(std::make_unique<SessionPlayers>(value.resumeWindow, value.maxConnections)) {}

WebTransportServer::~WebTransportServer() = default;

Peer WebTransportServer::addPeer() {
    if (provider) {
        throw std::logic_error("A WebTransport server holds one peer at a time, which it already has.");
    }

    if (options.certificate == Certificate::Files) {
        CertificateFiles::check(options.certificateFile, options.keyFile);
    }

    listener = std::make_unique<WebTransportListener>(jobs, options, *this);
    players->clear();
    provider = std::make_unique<WebTransportServerPeer>(shared_from_this());
    return Peer(provider->getClient());
}

int WebTransportServer::getPort() const noexcept {
    return listener ? listener->getPort() : 0;
}

std::string WebTransportServer::getCertificateHash() const {
    return listener ? listener->getCertificateHash() : std::string();
}

bool WebTransportServer::pump() {
    if (!listener) {
        return false;
    }

    heard = false;
    for (const std::uint32_t player : players->expire(getSeconds())) {
        events->addLeave(player, false);
        heard = true;
    }

    listener->pump();
    return heard;
}

void WebTransportServer::flush() {
    if (listener) {
        listener->flush();
    }
}

bool WebTransportServer::hasEvents() const noexcept {
    return !events->empty() || !failures.empty();
}

void WebTransportServer::receive(core::FunctionRef<void(const Event&)> visitor) {
    const std::vector<std::string> reading = std::exchange(failures, {});
    for (const std::string& message : reading) {
        visitor(Event{.kind = EventKind::Failed, .message = message});
    }
}

void WebTransportServer::detach() noexcept {
    if (listener) {
        listener->detach();
    }

    listener.reset();
    connections.clear();
    clients.clear();
    events->clear();
}

double WebTransportServer::getSeconds() const {
    return options.clock ? options.clock() : std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::uint32_t WebTransportServer::open(std::uint64_t datagramSize, std::string_view address) {
    const std::uint32_t connection = nextConnection++;
    connections.emplace(connection, Connection{.address = std::string(address), .ordered = MessageFraming::StreamReader(options.maxMessageSize), .unordered = MessageFraming::StreamReader(options.maxMessageSize), .datagramSize = datagramSize});
    return connection;
}

bool WebTransportServer::hasJoined(std::uint32_t connection) const {
    const auto found = connections.find(connection);
    return found != connections.end() && found->second.player != 0;
}

// A client that breaks the form of the messages loses its session, since what follows on its stream cannot be found. It sends nothing but its greeting before the welcome of the server, so an early message on the other stream breaks the form too.
void WebTransportServer::hear(std::uint32_t connection, Peer::Channel stream, std::span<const std::byte> data) {
    Connection& entry = connections.at(connection);
    heard = true;
    try {
        if (stream == Peer::Channel::ReliableOrdered) {
            entry.ordered.append(data);
            readOrdered(connection);
            return;
        }

        if (entry.player == 0) {
            drop(connection, "The client sent a message before its greeting.");
            return;
        }

        entry.unordered.append(data);
        MessageFraming::Message message;
        while (entry.unordered.next(message)) {
            take(entry.player, message);
        }
    } catch (const MessageFraming::Error& error) {
        drop(connection, error.what());
    }
}

void WebTransportServer::readOrdered(std::uint32_t connection) {
    MessageFraming::Message message;
    for (auto found = connections.find(connection); found != connections.end() && found->second.ordered.next(message); found = connections.find(connection)) {
        Connection& entry = found->second;
        if (entry.ready) {
            take(entry.player, message);
            continue;
        }

        if (entry.player != 0) {
            entry.ready = true;
            players->confirm(entry.player);
            continue;
        }

        try {
            join(connection, std::string_view(reinterpret_cast<const char*>(message.data.data()), message.data.size()));
        } catch (const std::invalid_argument&) {
            drop(connection, "The greeting of the client is damaged.");
            return;
        }
    }
}

// A client that proves with its key that it was a player takes its place back, also from a session of it that the server still held, since the client notices a loss before the server does. Any other client is a new player.
void WebTransportServer::join(std::uint32_t connection, std::string_view text) {
    if (text.size() > SessionGreeting::kMaxSize) {
        throw std::invalid_argument("The greeting is too large.");
    }

    const SessionGreeting::Hello hello = SessionGreeting::readHello(text);
    const bool returned = players->canReturn(hello.player, hello.key, getSeconds());
    const std::uint32_t player = returned ? hello.player : players->add();
    if (const auto held = clients.find(player); held != clients.end()) {
        drop(held->second.connection, "The player came back over another connection.", true);
    }

    Connection& entry = connections.at(connection);
    entry.player = player;
    clients.emplace(player, Client{.connection = connection});
    events->addJoin(player, entry.address, returned);

    const std::string welcome = SessionGreeting::write(SessionGreeting::Welcome{.player = player, .server = kServerPlayer, .maxMessageSize = options.maxMessageSize, .key = players->renew(player), .returned = returned});
    packet.clear();
    MessageFraming::writeStream(packet, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(welcome.data(), welcome.size())));
    listener->write(connection, Peer::Channel::ReliableOrdered, packet);
}

void WebTransportServer::take(std::uint32_t player, const MessageFraming::Message& message) {
    clients.at(player).receivedBytes += message.data.size();
    events->add(Peer::EventKind::Received, player, message.channel, message.data);
}

// A datagram that overtook the greeting is lost, as the network may lose any other.
void WebTransportServer::hearDatagram(std::uint32_t connection, std::span<const std::byte> datagram) {
    const std::uint32_t player = connections.at(connection).player;
    if (player == 0) {
        return;
    }

    try {
        take(player, MessageFraming::readPacket(datagram, WebTransportSession::kMaxDatagramSize));
    } catch (const MessageFraming::Error& error) {
        drop(connection, error.what());
    }

    heard = true;
}

void WebTransportServer::end(std::uint32_t connection, bool lost) {
    const std::uint32_t player = connections.at(connection).player;
    connections.erase(connection);
    heard = true;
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

void WebTransportServer::fail(std::string_view reason) {
    failures.emplace_back(reason);
    heard = true;
}

void WebTransportServer::drop(std::uint32_t connection, std::string_view reason, bool lost) {
    listener->close(connection, reason);
    end(connection, lost);
}

WebTransportServer::Client& WebTransportServer::getClient(std::uint32_t player) {
    const auto found = clients.find(player);
    if (found == clients.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", kServerPlayer, player));
    }

    return found->second;
}

// A message of the unreliable channel fills one datagram with its channel byte, and the server takes the room of the smallest datagram of its clients, or of the datagram that a session takes until its connection reports its own.
std::uint64_t WebTransportServer::getMaxMessageSize(Peer::Channel channel) const noexcept {
    if (channel != Peer::Channel::Unreliable) {
        return options.maxMessageSize;
    }

    std::uint64_t datagramSize = WebTransportSession::kDefaultDatagramSize;
    if (!connections.empty()) {
        const auto smallest = std::ranges::min_element(connections, {}, [](const auto& entry) { return entry.second.datagramSize; });
        datagramSize = smallest->second.datagramSize;
    }

    return datagramSize > MessageFraming::kPacketHeaderSize ? datagramSize - MessageFraming::kPacketHeaderSize : 0;
}

void WebTransportServer::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    Client& client = getClient(player);
    const std::uint64_t datagramSize = connections.at(client.connection).datagramSize;
    const std::uint64_t largest = channel == Peer::Channel::Unreliable && datagramSize > MessageFraming::kPacketHeaderSize ? datagramSize - MessageFraming::kPacketHeaderSize : getMaxMessageSize(channel);
    if (data.size() > largest && channel == Peer::Channel::Unreliable) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that one datagram of the session of the player {} carries. Send it on a reliable channel.", data.size(), largest, player));
    }

    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    if (channel != Peer::Channel::Unreliable && PeerBacklog::isFull(listener->getWaitingBytes(client.connection))) {
        PeerBacklog::report(player);
        drop(client.connection, PeerBacklog::kReason, true);
        return;
    }

    packet.clear();
    if (channel == Peer::Channel::Unreliable) {
        MessageFraming::writePacket(packet, channel, data);
    } else {
        MessageFraming::writeStream(packet, channel, data);
    }

    listener->write(client.connection, channel, packet);
    client.sentBytes += data.size();
}

void WebTransportServer::receivePeer(HaylenSink sink) {
    events->read(sink);
}

// QUIC measures the round trip of each session and counts the packets that the network lost.
Peer::Stats WebTransportServer::getStats(std::uint32_t player) {
    const Client& client = getClient(player);
    return Peer::Stats{.roundTrip = listener->getRoundTrip(client.connection), .loss = listener->getLoss(client.connection), .sentBytes = client.sentBytes, .receivedBytes = client.receivedBytes};
}

void WebTransportServer::disconnect(std::uint32_t player) {
    drop(getClient(player).connection, "The server disconnected the player.");
}

// The sessions close before the peer goes, so the clients hear that the server closed and nothing of them reaches the server.
void WebTransportServer::remove() noexcept {
    listener.reset();
    connections.clear();
    clients.clear();
    players->clear();
    failures.clear();
    events->clear();
    provider.reset();
}

} // namespace haylen::net
