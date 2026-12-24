#include "haylen/net/WebTransportServer.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerEvents.hpp"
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

    WebTransport::checkKeepAlive(settings.keepAlive);
    return std::shared_ptr<WebTransportServer>(new WebTransportServer(jobSystem, settings));
}

WebTransportServer::WebTransportServer(core::JobSystem& jobSystem, const Options& value) : jobs(jobSystem), options(value), events(std::make_unique<PeerEvents>()) {}

WebTransportServer::~WebTransportServer() = default;

Peer WebTransportServer::addPeer() {
    if (provider) {
        throw std::logic_error("A WebTransport server holds one peer at a time, which it already has.");
    }

    listener = std::make_unique<WebTransportListener>(jobs, options, *this);
    nextPlayer = kServerPlayer + 1;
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
    for (const std::string& text : reading) {
        visitor(Event{.kind = EventKind::Failed, .text = text});
    }
}

void WebTransportServer::detach() noexcept {
    if (listener) {
        listener->detach();
    }

    listener.reset();
    clients.clear();
    events->clear();
}

std::uint32_t WebTransportServer::admit() noexcept {
    return nextPlayer++;
}

void WebTransportServer::join(std::uint32_t player, std::uint64_t datagramSize, std::string_view address) {
    clients.emplace(player, Client{.ordered = MessageFraming::StreamReader(options.maxMessageSize), .unordered = MessageFraming::StreamReader(options.maxMessageSize), .datagramSize = datagramSize});
    events->addJoin(player, address);
    heard = true;
}

// A client that breaks the form of the messages loses its session, since what follows on its stream cannot be found.
void WebTransportServer::hear(std::uint32_t player, Peer::Channel stream, std::span<const std::byte> data) {
    Client& client = clients.at(player);
    MessageFraming::StreamReader& reader = stream == Peer::Channel::ReliableOrdered ? client.ordered : client.unordered;
    reader.append(data);
    MessageFraming::Message message;
    try {
        while (reader.next(message)) {
            client.receivedBytes += message.data.size();
            events->add(Peer::EventKind::Received, player, message.channel, message.data);
        }
    } catch (const MessageFraming::Error& error) {
        drop(player, error.what());
    }

    heard = true;
}

void WebTransportServer::hearDatagram(std::uint32_t player, std::span<const std::byte> datagram) {
    Client& client = clients.at(player);
    try {
        const MessageFraming::Message message = MessageFraming::readPacket(datagram, WebTransportSession::kMaxDatagramSize);
        client.receivedBytes += message.data.size();
        events->add(Peer::EventKind::Received, player, message.channel, message.data);
    } catch (const MessageFraming::Error& error) {
        drop(player, error.what());
    }

    heard = true;
}

void WebTransportServer::leave(std::uint32_t player) {
    clients.erase(player);
    events->add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
    heard = true;
}

void WebTransportServer::fail(std::string_view reason) {
    failures.emplace_back(reason);
    heard = true;
}

void WebTransportServer::drop(std::uint32_t player, std::string_view reason) {
    listener->close(player, reason);
    leave(player);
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
    if (!clients.empty()) {
        const auto smallest = std::ranges::min_element(clients, {}, [](const auto& entry) { return entry.second.datagramSize; });
        datagramSize = smallest->second.datagramSize;
    }

    return datagramSize > MessageFraming::kPacketHeaderSize ? datagramSize - MessageFraming::kPacketHeaderSize : 0;
}

void WebTransportServer::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    Client& client = getClient(player);
    const std::uint64_t largest = channel == Peer::Channel::Unreliable && client.datagramSize > MessageFraming::kPacketHeaderSize ? client.datagramSize - MessageFraming::kPacketHeaderSize : getMaxMessageSize(channel);
    if (data.size() > largest && channel == Peer::Channel::Unreliable) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that one datagram of the session of the player {} carries. Send it on a reliable channel.", data.size(), largest, player));
    }

    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    if (channel != Peer::Channel::Unreliable && PeerBacklog::isFull(listener->getWaitingBytes(player))) {
        PeerBacklog::report(player);
        drop(player, PeerBacklog::kReason);
        return;
    }

    packet.clear();
    if (channel == Peer::Channel::Unreliable) {
        MessageFraming::writePacket(packet, channel, data);
    } else {
        MessageFraming::writeStream(packet, channel, data);
    }

    listener->write(player, channel, packet);
    client.sentBytes += data.size();
}

void WebTransportServer::receivePeer(HaylenSink sink) {
    events->read(sink);
}

// QUIC measures the round trip of each session and counts the packets that the network lost.
Peer::Stats WebTransportServer::getStats(std::uint32_t player) {
    const Client& client = getClient(player);
    return Peer::Stats{.roundTrip = listener->getRoundTrip(player), .loss = listener->getLoss(player), .sentBytes = client.sentBytes, .receivedBytes = client.receivedBytes};
}

void WebTransportServer::disconnect(std::uint32_t player) {
    static_cast<void>(getClient(player));
    drop(player, "The server disconnected the player.");
}

// The sessions close before the peer goes, so the clients hear that the server closed and nothing of them reaches the server.
void WebTransportServer::remove() noexcept {
    listener.reset();
    clients.clear();
    failures.clear();
    events->clear();
    provider.reset();
}

} // namespace haylen::net
