#include "haylen/net/WebTransportSession.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <random>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/WebSocket.hpp"
#include "net/PeerEvents.hpp"
#include "net/SessionGreeting.hpp"
#include "net/WebTransportPeer.hpp"

namespace haylen::net {

std::shared_ptr<WebTransportSession> WebTransportSession::create(platform::WebTransportsClient service, Options options, const ConnectFallback& connectFallback) {
    WebTransport::checkAddress(options.url, options.serverCertificateHashes);
    WebTransport::checkKeepAlive(options.keepAlive);
    WebSocket::checkReconnect(options.reconnect);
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

WebTransportSession::WebTransportSession(platform::WebTransportsClient value, Options settings) : service(value), options(std::move(settings)), random(std::random_device{}()), events(std::make_unique<PeerEvents>()) {}

WebTransportSession::~WebTransportSession() = default;

bool WebTransportSession::hasEvents() const noexcept {
    return !notices.waiting.empty() || !events->empty();
}

Peer WebTransportSession::addPeer() {
    if (added) {
        throw std::logic_error("A WebTransport session holds the peer of one player, which it already has.");
    }

    if (fallbackPeer) {
        added = true;
        Peer peer = std::move(*fallbackPeer);
        fallbackPeer.reset();
        return peer;
    }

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
        visitor(Event{.kind = entry.kind, .code = entry.code, .message = std::string_view(reinterpret_cast<const char*>(data.data()), data.size())});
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
        return maxMessageSize;
    }

    return datagramSize > MessageFraming::kPacketHeaderSize ? datagramSize - MessageFraming::kPacketHeaderSize : 0;
}

void WebTransportSession::pump(double seconds) {
    now = seconds;
    releaseClosed();
    if (nextAttemptAt && now >= *nextAttemptAt) {
        nextAttemptAt.reset();
        open();
    }
}

// Each connection starts with streams and readers of its own, since what the last one still carried is lost.
void WebTransportSession::open() {
    closed = false;
    orderedStream = -1;
    unorderedStream = -1;
    orderedReader = MessageFraming::StreamReader(kMaxReliableSize);
    unorderedReader = MessageFraming::StreamReader(kMaxReliableSize);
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
        orderedStream = connection.openStream({.bidirectional = true});
        unorderedStream = connection.openStream({.bidirectional = true});
        return true;
    } catch (const core::ContractError& error) {
        end({.kind = EventKind::Failed}, error.what());
        return false;
    }
}

// The messages after the end of a stream of the session can no longer arrive, so the session ends.
void WebTransportSession::loseStream(std::int64_t stream) {
    if (stream == orderedStream || stream == unorderedStream) {
        end({.kind = EventKind::Failed}, "The server ended a stream of the WebTransport session.");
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
    fallback = connectFallback(options.fallbackUrl, options.reconnect);
    fallbackPeer.emplace(fallback->addPeer());
    const std::string sentence = std::format("This platform has no WebTransport client, so the session reaches \"{}\" over a WebSocket, whose unreliable channel delivers every message once and in order.", options.fallbackUrl);
    notices.add({.kind = EventKind::Fallback}, std::as_bytes(std::span(sentence.data(), sentence.size())));

    // clang-format off
    fallback->failed.connect([this](const Failure& failure) {
        notices.add({.kind = EventKind::Failed, .code = failure.code}, std::as_bytes(std::span(failure.message.data(), failure.message.size())));
    }, {.owner = lifetime.getLifetime()});
    fallback->reconnecting.connect([this](int, float) {
        constexpr std::string_view kLost = "The connection to the server ended.";
        notices.add({.kind = EventKind::Reconnecting}, std::as_bytes(std::span(kLost)));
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
        datagramSize = event.maxDatagramSize;
        if (openStreams()) {
            greet();
        }

        return;
    case platform::WebTransportsClient::EventKind::StreamOpened:
        connection.resetStream(event.stream, 0);
        return;
    case platform::WebTransportsClient::EventKind::Received:
        receivedBytes += event.data.size();
        read(event.stream, event.data);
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
        if (!canReconnect()) {
            notices.add({.kind = EventKind::Failed, .code = Failure::readCode(event.code)}, std::as_bytes(std::span(event.message)));
        }

        return;
    case platform::WebTransportsClient::EventKind::Closed:
        end({.kind = EventKind::Closed}, event.message);
        return;
    }
}

// The client speaks first on the ordered stream, and a player that comes back shows the key of its last welcome.
void WebTransportSession::greet() {
    writeText(SessionGreeting::write(SessionGreeting::Hello{.player = localPlayer, .key = key}));
}

void WebTransportSession::writeText(std::string_view text) {
    outgoing.clear();
    MessageFraming::writeStream(outgoing, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(text.data(), text.size())));
    connection.write(orderedStream, outgoing);
}

// A server that does not know the player any more, such as one that started again, welcomes it as a new one.
void WebTransportSession::join(std::string_view text) {
    SessionGreeting::Welcome welcome = SessionGreeting::readWelcome(text, kMaxReliableSize);
    if (!key.empty() && !welcome.returned) {
        core::Log::info("The server at \"{}\" no longer holds the place of the player {}, since its window to resume ended or the server started again, so it joined as the new player {}.", options.url, localPlayer, welcome.player);
    }

    localPlayer = welcome.player;
    serverPlayer = welcome.server;
    maxMessageSize = welcome.maxMessageSize;
    key = std::move(welcome.key);
    joined = true;
    left = false;
    attempt = 0;
    events->addJoin(serverPlayer, {}, welcome.returned);
    writeText(SessionGreeting::kReady);
}

// A datagram that overtook the welcome is lost, as the network may lose any other.
void WebTransportSession::readDatagram(std::span<const std::byte> data) {
    receivedBytes += data.size();
    if (!joined) {
        return;
    }

    try {
        const MessageFraming::Message message = MessageFraming::readPacket(data, kMaxDatagramSize);
        events->add(Peer::EventKind::Received, serverPlayer, message.channel, message.data);
    } catch (const MessageFraming::Error& error) {
        refuse(error.what());
    }
}

// The first message of the ordered stream is the welcome. The messages of the other stream may overtake it, so they wait for it. Bytes that the framing refuses end the session, since what follows them on the stream cannot be found.
void WebTransportSession::read(std::int64_t stream, std::span<const std::byte> data) {
    (stream == orderedStream ? orderedReader : unorderedReader).append(data);
    try {
        MessageFraming::Message message;
        if (!joined) {
            if (!orderedReader.next(message)) {
                return;
            }

            join(std::string_view(reinterpret_cast<const char*>(message.data.data()), message.data.size()));
        }

        for (MessageFraming::StreamReader* reader : {&orderedReader, &unorderedReader}) {
            while (joined && reader->next(message)) {
                events->add(Peer::EventKind::Received, serverPlayer, message.channel, message.data);
            }
        }
    } catch (const MessageFraming::Error& error) {
        refuse(error.what());
    } catch (const std::invalid_argument& error) {
        refuse(std::format("The server at \"{}\" is no server of a session of players. {}", options.url, error.what()));
    }
}

void WebTransportSession::refuse(std::string_view text) {
    closed = true;
    finish({.kind = EventKind::Failed, .code = Failure::Code::BadData}, text);
}

bool WebTransportSession::canReconnect() const noexcept {
    return options.reconnect.enabled && !ended && (options.reconnect.maxAttempts == 0 || attempt < options.reconnect.maxAttempts);
}

// The connection ended from inside its own call, so the session lets it go at its next call.
void WebTransportSession::end(const Entry& notice, std::string_view text) {
    closed = true;
    if (!canReconnect()) {
        finish(notice, text);
        return;
    }

    ++attempt;
    nextAttemptAt = now + static_cast<double>(WebSocket::getWait(options.reconnect, attempt, random.nextFloat()));
    notices.add({.kind = EventKind::Reconnecting}, std::as_bytes(std::span(text.data(), text.size())));
    if (joined) {
        leave();
    }
}

void WebTransportSession::finish(const Entry& notice, std::string_view text) {
    ended = true;
    notices.add(notice, std::as_bytes(std::span(text.data(), text.size())));
    leave();
}

// The peer hears its server leave once for each time that it joined, once for a session that ended before it ever did, and once more when a session that waited to return ended for good.
void WebTransportSession::leave() {
    joined = false;
    const bool first = !std::exchange(left, true);
    if (!first && !(mayReturn && ended)) {
        return;
    }

    mayReturn = !ended && !key.empty();
    events->addLeave(serverPlayer, mayReturn);
}

void WebTransportSession::releaseClosed() {
    if (closed && connected) {
        connection.release();
        connected = false;
    }
}

void WebTransportSession::checkJoined(std::uint32_t player) const {
    if (!joined || player != serverPlayer) {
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
    ended = true;
    connection.release();
    connected = false;
    leave();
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
    ended = true;
    nextAttemptAt.reset();
    joined = false;
}

} // namespace haylen::net
