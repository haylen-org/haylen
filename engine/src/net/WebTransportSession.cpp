#include "haylen/net/WebTransportSession.hpp"

#include <format>
#include <functional>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/WebSocket.hpp"
#include "net/PeerEvents.hpp"
#include "net/WebTransportPeer.hpp"

namespace haylen::net {

std::shared_ptr<WebTransportSession> WebTransportSession::create(platform::WebTransportsClient service, Options options, const ConnectFallback& connectFallback) {
    WebTransport::checkAddress(options.url, options.serverCertificateHashes);
    WebTransport::checkKeepAlive(options.keepAlive);
    if (options.serverPlayer == 0) {
        throw std::invalid_argument("The server of a WebTransport session has an ID above 0.");
    }

    const bool fallingBack = !service.isPresent() && !options.fallbackUrl.empty();
    if (!options.fallbackUrl.empty() && !options.fallbackUrl.starts_with("ws://") && !options.fallbackUrl.starts_with("wss://")) {
        throw std::invalid_argument(std::format("The fallback address \"{}\" of a WebTransport session must start with \"ws://\" or \"wss://\".", options.fallbackUrl));
    }

    if (!service.isPresent() && !fallingBack) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(platform::WebTransportsClient::kAbsent));
    }

    if (fallingBack && !connectFallback) {
        throw std::logic_error("A WebTransport session that falls back to a WebSocket needs the function that connects it.");
    }

    std::shared_ptr<WebTransportSession> session(new WebTransportSession(service, std::move(options)));
    if (fallingBack) {
        session->fallBack(connectFallback);
    }

    return session;
}

WebTransportSession::WebTransportSession(platform::WebTransportsClient value, Options settings) : service(value), options(std::move(settings)), events(std::make_unique<PeerEvents>()) {}

WebTransportSession::~WebTransportSession() = default;

bool WebTransportSession::hasEvents() const noexcept {
    return !notices.waiting.empty() || !events->empty();
}

Peer WebTransportSession::addPeer(std::uint32_t player) {
    if (player == 0 || player == options.serverPlayer) {
        throw std::invalid_argument(std::format("The player of a WebTransport session has an ID above 0 other than the {} of its server.", options.serverPlayer));
    }

    if (added) {
        throw std::logic_error("A WebTransport session holds the peer of one player, which it already has.");
    }

    if (fallbackPeer) {
        added = true;
        Peer peer = std::move(*fallbackPeer);
        fallbackPeer.reset();
        return peer;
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
        visitor(Event{.kind = entry.kind, .text = std::string_view(reinterpret_cast<const char*>(data.data()), data.size()), .code = entry.code});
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

void WebTransportSession::Entries::clear() noexcept {
    waiting.clear();
    waitingBytes.clear();
}

std::span<const std::byte> WebTransportSession::Entries::getData(const Entry& entry) const noexcept {
    return {readingBytes.data() + entry.offset, entry.size};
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
    connection = service.open({.url = options.url, .serverCertificateHashes = hashes, .keepAlive = options.keepAlive}, core::ContractCallback::make(std::move(report)));
    connected = true;
}

// The server takes the stream that opened first as the one of the ordered messages, by its ID.
bool WebTransportSession::openStreams() {
    try {
        orderedStream = connection.openStream(true);
        unorderedStream = connection.openStream(true);
        return true;
    } catch (const core::ContractError& error) {
        fail(Failure::Code::Failed, error.what());
        return false;
    }
}

// The messages after the end of a stream of the session can no longer arrive, so the session ends.
void WebTransportSession::loseStream(std::int64_t stream) {
    if (stream == orderedStream || stream == unorderedStream) {
        fail(Failure::Code::Failed, "The server ended a stream of the WebTransport session.");
    }
}

void WebTransportSession::write(Peer::Channel channel, std::span<const std::byte> data) const {
    switch (channel) {
    case Peer::Channel::ReliableOrdered:
        connection.write(orderedStream, data);
        return;
    case Peer::Channel::ReliableUnordered:
        connection.write(unorderedStream, data);
        return;
    case Peer::Channel::Unreliable:
        connection.sendDatagram(data);
        return;
    }
}

// The peer joins the socket before the socket delivers anything, which it does only when it pumps, so the welcome of the server reaches the peer. The session tells the failures and the close of the socket as it tells those of a connection, and the end of its lifetime keeps the socket from calling a session that is gone.
void WebTransportSession::fallBack(const ConnectFallback& connectFallback) {
    fallback = connectFallback(options.fallbackUrl);
    fallbackPeer.emplace(fallback->addPeer());
    const std::string sentence = std::format("This platform has no WebTransport client, so the session reaches \"{}\" over a WebSocket, whose unreliable channel delivers every message once and in order.", options.fallbackUrl);
    notices.add({.kind = EventKind::Fallback}, std::as_bytes(std::span(sentence.data(), sentence.size())));

    // clang-format off
    fallback->failed.connect([this](const Failure& failure) {
        notices.add({.kind = EventKind::Failed, .code = failure.code}, std::as_bytes(std::span(failure.message.data(), failure.message.size())));
    }, {.owner = lifetime.getLifetime()});
    fallback->closed.connect([this](int, std::string_view reason) {
        notices.add({.kind = EventKind::Closed}, std::as_bytes(std::span(reason.data(), reason.size())));
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

// The connection reports on the frame thread, and nothing it reports after the session ended reaches the app.
void WebTransportSession::hear(const platform::WebTransportsClient::Event& event) {
    if (closed) {
        return;
    }

    switch (event.kind) {
    case platform::WebTransportsClient::EventKind::Opened:
        if (!openStreams()) {
            return;
        }

        joined = true;
        datagramSize = event.maxDatagramSize;
        events->add(Peer::EventKind::Joined, options.serverPlayer, Peer::Channel::ReliableOrdered, {});
        return;
    case platform::WebTransportsClient::EventKind::StreamOpened:
        connection.resetStream(event.stream, 0);
        return;
    case platform::WebTransportsClient::EventKind::Received:
        receivedBytes += event.data.size();
        read(event.stream == orderedStream ? orderedReader : unorderedReader, event.data);
        return;
    case platform::WebTransportsClient::EventKind::Finished:
    case platform::WebTransportsClient::EventKind::Reset:
    case platform::WebTransportsClient::EventKind::Stopped:
        loseStream(event.stream);
        return;
    case platform::WebTransportsClient::EventKind::Datagram:
        readDatagram(event.data);
        return;
    case platform::WebTransportsClient::EventKind::Measured:
        roundTrip = event.roundTrip;
        return;
    case platform::WebTransportsClient::EventKind::Failed:
        notices.add({.kind = EventKind::Failed}, std::as_bytes(std::span(event.text.data(), event.text.size())));
        return;
    case platform::WebTransportsClient::EventKind::Closed:
        end({.kind = EventKind::Closed}, event.text);
        return;
    }
}

void WebTransportSession::readDatagram(std::span<const std::byte> data) {
    receivedBytes += data.size();
    try {
        const MessageFraming::Message message = MessageFraming::readPacket(data, kMaxDatagramSize);
        events->add(Peer::EventKind::Received, options.serverPlayer, message.channel, message.data);
    } catch (const MessageFraming::Error& error) {
        fail(Failure::Code::BadData, error.what());
    }
}

// Bytes that the framing refuses end the session, since what follows them on the stream cannot be found.
void WebTransportSession::read(MessageFraming::StreamReader& reader, std::span<const std::byte> data) {
    reader.append(data);
    MessageFraming::Message message;
    try {
        while (reader.next(message)) {
            events->add(Peer::EventKind::Received, options.serverPlayer, message.channel, message.data);
        }
    } catch (const MessageFraming::Error& error) {
        fail(Failure::Code::BadData, error.what());
    }
}

void WebTransportSession::fail(Failure::Code code, std::string_view text) {
    end({.kind = EventKind::Failed, .code = code}, text);
}

// The connection ended from inside its own call, so the session lets it go at its next call. The peer hears its server leave whether or not it joined.
void WebTransportSession::end(const Entry& notice, std::string_view text) {
    closed = true;
    notices.add(notice, std::as_bytes(std::span(text.data(), text.size())));
    joined = false;
    events->add(Peer::EventKind::Left, options.serverPlayer, Peer::Channel::ReliableOrdered, {});
}

void WebTransportSession::releaseClosed() {
    if (closed && connected) {
        connection.release();
        connected = false;
    }
}

void WebTransportSession::checkJoined(std::uint32_t player) const {
    if (player != options.serverPlayer || !joined) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", localPlayer, player));
    }
}

void WebTransportSession::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    releaseClosed();
    checkJoined(player);
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest && channel == Peer::Channel::Unreliable) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that one datagram of this WebTransport session carries. Send it on a reliable channel.", data.size(), largest));
    }

    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    outgoing.clear();
    if (channel == Peer::Channel::Unreliable) {
        MessageFraming::writePacket(outgoing, channel, data);
    } else {
        MessageFraming::writeStream(outgoing, channel, data);
    }

    write(channel, outgoing);
    sentBytes += data.size();
}

void WebTransportSession::receivePeer(HaylenSink sink) {
    releaseClosed();
    events->read(sink);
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
    events->add(Peer::EventKind::Left, options.serverPlayer, Peer::Channel::ReliableOrdered, {});
}

// The server hears the session close, and destroying the provider ends the peer, which makes no call after that.
void WebTransportSession::remove() {
    detach();
    events->clear();
    notices.clear();
    provider.reset();
}

void WebTransportSession::detach() noexcept {
    if (connected) {
        connection.release();
        connected = false;
    }

    closed = true;
    joined = false;
}

} // namespace haylen::net
