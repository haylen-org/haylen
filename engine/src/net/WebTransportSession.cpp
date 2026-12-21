#include "haylen/net/WebTransportSession.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <functional>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "net/WebTransportPeer.hpp"

namespace haylen::net {

std::shared_ptr<WebTransportSession> WebTransportSession::create(platform::WebTransportsClient service, Options options) {
    if (!service.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(platform::WebTransportsClient::kAbsent));
    }

    if (!options.url.starts_with("https://")) {
        throw std::invalid_argument(std::format("The WebTransport address \"{}\" must start with \"https://\".", options.url));
    }

    if (options.serverPlayer == 0) {
        throw std::invalid_argument("The server of a WebTransport session has an ID above 0.");
    }

    for (const std::string& hash : options.serverCertificateHashes) {
        const bool hexadecimal = std::ranges::all_of(hash, [](char value) { return std::isxdigit(static_cast<unsigned char>(value)) != 0; });
        if (hash.size() != 64 || !hexadecimal) {
            throw std::invalid_argument(std::format("The certificate hash \"{}\" of a WebTransport session is not the 64 hexadecimal digits of a SHA-256 hash.", hash));
        }
    }

    return std::shared_ptr<WebTransportSession>(new WebTransportSession(service, std::move(options)));
}

WebTransportSession::WebTransportSession(platform::WebTransportsClient value, Options settings) : service(value), options(std::move(settings)) {}

WebTransportSession::~WebTransportSession() = default;

Peer WebTransportSession::addPeer(std::uint32_t player) {
    if (player == 0 || player == options.serverPlayer) {
        throw std::invalid_argument(std::format("The player of a WebTransport session has an ID above 0 other than the {} of its server.", options.serverPlayer));
    }

    if (added) {
        throw std::logic_error("A WebTransport session holds the peer of one player, which it already has.");
    }

    localPlayer = player;
    open();
    added = true;
    provider = std::make_unique<WebTransportPeer>(shared_from_this());
    return Peer(provider->getClient());
}

// Hands the visitor a copy of the events, so events that arrive while it runs wait for the next reading.
void WebTransportSession::receive(core::FunctionRef<void(const Event&)> visitor) {
    releaseClosed();
    notices.swap();
    for (const Entry& entry : notices.reading) {
        const std::span<const std::byte> data = notices.getData(entry);
        visitor(Event{.kind = entry.notice, .text = std::string_view(reinterpret_cast<const char*>(data.data()), data.size())});
    }
}

void WebTransportSession::Entries::add(Entry entry, std::span<const std::byte> data) {
    entry.offset = waitingBytes.size();
    entry.size = data.size();
    waitingBytes.insert(waitingBytes.end(), data.begin(), data.end());
    waiting.push_back(entry);
}

void WebTransportSession::Entries::swap() {
    reading.clear();
    readingBytes.clear();
    std::swap(waiting, reading);
    std::swap(waitingBytes, readingBytes);
}

std::span<const std::byte> WebTransportSession::Entries::getData(const Entry& entry) const noexcept {
    return {readingBytes.data() + entry.offset, entry.size};
}

platform::WebTransportConnectionClient::Stream WebTransportSession::toStream(Peer::Channel channel) noexcept {
    switch (channel) {
    case Peer::Channel::ReliableOrdered:
        return platform::WebTransportConnectionClient::Stream::Ordered;
    case Peer::Channel::ReliableUnordered:
        return platform::WebTransportConnectionClient::Stream::Unordered;
    case Peer::Channel::Unreliable:
        return platform::WebTransportConnectionClient::Stream::Datagrams;
    }

    return platform::WebTransportConnectionClient::Stream::Ordered;
}

// A message of the unreliable channel fills one datagram with its channel byte.
std::uint64_t WebTransportSession::getMaxMessageSize(Peer::Channel channel) const noexcept {
    if (channel != Peer::Channel::Unreliable) {
        return kMaxReliableSize;
    }

    return datagramSize > MessageFraming::kPacketHeaderSize ? datagramSize - MessageFraming::kPacketHeaderSize : 0;
}

void WebTransportSession::open() {
    std::vector<HaylenString> hashes;
    hashes.reserve(options.serverCertificateHashes.size());
    for (const std::string& hash : options.serverCertificateHashes) {
        hashes.push_back(core::ContractValues::toC(hash));
    }

    std::function<void(const platform::WebTransportsClient::Event&)> report = [this](const platform::WebTransportsClient::Event& event) { hear(event); };
    connection = service.open(options.url, hashes, core::ContractCallback::make(std::move(report)));
    connected = true;
}

// The connection reports on the frame thread, and nothing it reports after the session ended reaches the app.
void WebTransportSession::hear(const platform::WebTransportsClient::Event& event) {
    if (closed) {
        return;
    }

    switch (event.kind) {
    case platform::WebTransportsClient::EventKind::Opened:
        joined = true;
        datagramSize = event.maxDatagramSize;
        arrivals.add({.kind = Peer::EventKind::Joined}, {});
        return;
    case platform::WebTransportsClient::EventKind::Received:
        receivedBytes += event.data.size();
        if (event.stream == platform::WebTransportConnectionClient::Stream::Datagrams) {
            try {
                const MessageFraming::Message message = MessageFraming::readPacket(event.data, getMaxMessageSize(Peer::Channel::Unreliable));
                arrivals.add({.kind = Peer::EventKind::Received, .channel = message.channel}, message.data);
            } catch (const MessageFraming::Error& error) {
                end(EventKind::Failed, error.what());
            }

            return;
        }

        read(event.stream == platform::WebTransportConnectionClient::Stream::Ordered ? orderedReader : unorderedReader, event.data);
        return;
    case platform::WebTransportsClient::EventKind::Measured:
        roundTrip = event.roundTrip;
        return;
    case platform::WebTransportsClient::EventKind::Failed:
        notices.add({.notice = EventKind::Failed}, std::as_bytes(std::span(event.text.data(), event.text.size())));
        return;
    case platform::WebTransportsClient::EventKind::Closed:
        end(EventKind::Closed, event.text);
        return;
    }
}

// Bytes that the framing refuses end the session, since what follows them on the stream cannot be found.
void WebTransportSession::read(MessageFraming::StreamReader& reader, std::span<const std::byte> data) {
    reader.append(data);
    MessageFraming::Message message;
    try {
        while (reader.next(message)) {
            arrivals.add({.kind = Peer::EventKind::Received, .channel = message.channel}, message.data);
        }
    } catch (const MessageFraming::Error& error) {
        end(EventKind::Failed, error.what());
    }
}

// The connection ended from inside its own call, so the session lets it go at its next call.
void WebTransportSession::end(EventKind notice, std::string_view text) {
    closed = true;
    notices.add({.notice = notice}, std::as_bytes(std::span(text.data(), text.size())));
    if (joined) {
        joined = false;
        arrivals.add({.kind = Peer::EventKind::Left}, {});
    }
}

void WebTransportSession::releaseClosed() {
    if (closed && connected) {
        connection.release();
        connected = false;
    }
}

void WebTransportSession::checkJoined(std::uint32_t player) const {
    if (player != options.serverPlayer || !joined) {
        throw std::invalid_argument(std::format("The player {} does not reach the player {}.", localPlayer, player));
    }
}

void WebTransportSession::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    releaseClosed();
    checkJoined(player);
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest && channel == Peer::Channel::Unreliable) {
        throw std::invalid_argument(std::format("A message of {} bytes is larger than the {} bytes that one datagram of this WebTransport session carries. Send it on a reliable channel.", data.size(), largest));
    }

    if (data.size() > largest) {
        throw std::invalid_argument(std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    outgoing.clear();
    if (channel == Peer::Channel::Unreliable) {
        MessageFraming::writePacket(outgoing, channel, data);
    } else {
        MessageFraming::writeStream(outgoing, channel, data);
    }

    connection.write(toStream(channel), outgoing);
    sentBytes += data.size();
}

void WebTransportSession::receivePeer(core::FunctionRef<void(const Peer::Event&)> visitor) {
    releaseClosed();
    arrivals.swap();
    for (const Entry& entry : arrivals.reading) {
        visitor(Peer::Event{.kind = entry.kind, .player = options.serverPlayer, .channel = entry.channel, .data = arrivals.getData(entry)});
    }
}

// WebTransport tells no loss of datagrams, since a datagram that is lost leaves no trace, so the loss stays 0.
Peer::Stats WebTransportSession::getStats(std::uint32_t player) const {
    checkJoined(player);
    return Peer::Stats{.roundTrip = roundTrip, .loss = 0.0F, .sentBytes = sentBytes, .receivedBytes = receivedBytes};
}

// The server hears the session close, and this side hears the server leave at once.
void WebTransportSession::disconnect(std::uint32_t player) {
    releaseClosed();
    checkJoined(player);
    closed = true;
    joined = false;
    connection.release();
    connected = false;
    arrivals.add({.kind = Peer::EventKind::Left}, {});
}

// The server hears the session close, and destroying the provider ends the peer, which makes no call after that.
void WebTransportSession::remove() {
    if (connected) {
        connection.release();
        connected = false;
    }

    closed = true;
    joined = false;
    arrivals = {};
    notices = {};
    provider.reset();
}

} // namespace haylen::net
