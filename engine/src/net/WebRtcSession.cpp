#include "haylen/net/WebRtcSession.hpp"

#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Crypto.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"
#include "net/PeerEvents.hpp"
#include "net/WebRtcPeer.hpp"
#include "net/WebRtcSignal.hpp"

namespace haylen::net {

std::shared_ptr<WebRtcSession> WebRtcSession::create(platform::PeerConnectionsClient service, const Options& options) {
    if (!service.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(platform::PeerConnectionsClient::kAbsent));
    }

    if (!std::isfinite(options.signalTimeout) || options.signalTimeout <= 0.0) {
        throw std::invalid_argument("A WebRTC session needs a wait for signals of more than 0 seconds.");
    }

    return std::shared_ptr<WebRtcSession>(new WebRtcSession(service, writeConfiguration(options), options));
}

WebRtcSession::WebRtcSession(platform::PeerConnectionsClient value, std::string json, const Options& settings) : service(value), configuration(std::move(json)), localAddresses(settings.localAddresses), signalTimeout(settings.signalTimeout), events(std::make_unique<PeerEvents>()) {}

WebRtcSession::~WebRtcSession() = default;

bool WebRtcSession::hasEvents() const noexcept {
    return !notices.waiting.empty() || !events->empty();
}

// The configuration is the `RTCConfiguration` of the browser, which every platform reads the same way.
std::string WebRtcSession::writeConfiguration(const Options& options) {
    core::Json servers = core::Json::array();
    for (const IceServer& server : options.iceServers) {
        if (server.urls.empty()) {
            throw std::invalid_argument("Every ICE server of a WebRTC session needs one address or more in \"urls\".");
        }

        core::Json entry{{"urls", server.urls}};
        if (!server.username.empty()) {
            entry["username"] = server.username;
        }

        if (!server.credential.empty()) {
            entry["credential"] = server.credential;
        }

        servers.push_back(std::move(entry));
    }

    return core::Json{{"iceServers", std::move(servers)}}.dump();
}

Peer WebRtcSession::addPeer(Peer::Role value, std::uint32_t player) {
    if (player == 0) {
        throw std::invalid_argument("The player of a WebRTC session has an ID above 0.");
    }

    if (added) {
        throw std::logic_error("A WebRTC session holds the peer of one player, which it already has.");
    }

    role = value;
    localPlayer = player;
    added = true;
    provider = std::make_unique<WebRtcPeer>(shared_from_this());
    return Peer(provider->getClient());
}

void WebRtcSession::connect(std::uint32_t player) {
    offer(player);
}

// The number is random, so a player whose app started again never offers an attempt that the other side knows.
void WebRtcSession::offer(std::uint32_t player) {
    const std::vector<std::uint8_t> number = core::Crypto::randomBytes(sizeof(std::uint32_t));
    Link& link = open(player, core::ByteReader(std::as_bytes(std::span(number))).readInteger<std::uint32_t>());
    link.offered = true;
    try {
        link.connection.offer();
    } catch (...) {
        drop(player);
        throw;
    }
}

void WebRtcSession::answer(std::uint32_t player, std::uint32_t attempt, std::string_view text) {
    Link& link = open(player, attempt);
    link.answered = true;
    try {
        link.connection.signal(text);
    } catch (...) {
        drop(player);
        throw;
    }
}

// The two sides may connect at once, lose a connection at different moments or start again while an old signal is on its way. An offer of another attempt takes the place of the connection that this side has, and a signal of an attempt that ended changes nothing.
void WebRtcSession::signal(std::uint32_t player, std::string_view text) {
    if (added && !provider) {
        return;
    }

    releaseClosed();
    const auto found = links.find(player);
    if (found == links.end()) {
        checkConnection(role, localPlayer, player, false, links.size());
    }

    WebRtcSignal::Received received;
    try {
        received = WebRtcSignal::read(text, localAddresses);
    } catch (const std::invalid_argument& error) {
        giveUp(player, Failure::Code::BadData, std::format("The player {} sent a signal that breaks the form of a WebRTC connection. {}", player, error.what()));
        return;
    }

    if (!received.text) {
        return;
    }

    if (found != links.end() && found->second.attempt == received.attempt) {
        found->second.answered = true;
        found->second.connection.signal(*received.text);
        return;
    }

    if (!received.offers) {
        return;
    }

    // Of two players who offer at once, the one with the lower ID offers again and the other one answers, also when the first offer of the lower one never arrived.
    const bool both = found != links.end() && found->second.offered && !found->second.answered;
    drop(player);
    if (both && localPlayer < player) {
        offer(player);
        return;
    }

    answer(player, received.attempt, *received.text);
}

// A connection that failed by itself told the app so already and closes on its own.
void WebRtcSession::update(double now) {
    for (auto entry = links.begin(); entry != links.end();) {
        const std::uint32_t player = entry->first;
        Link& link = entry->second;
        ++entry;
        if (link.joined || link.failed || link.closed) {
            continue;
        }

        if (!link.startedAt) {
            link.startedAt = now;
        }

        if (!link.answered) {
            if (now - *link.startedAt > signalTimeout) {
                giveUp(player, Failure::Code::Timeout, std::format("The player {} answered no signal of its WebRTC connection within {} seconds.", player, signalTimeout));
            }

            continue;
        }

        if (!link.answeredAt) {
            link.answeredAt = now;
        }

        if (now - *link.answeredAt > kOpenTime) {
            giveUp(player, Failure::Code::Failed, std::format("The WebRTC connection to the player {} did not open within {} seconds. A TURN server carries the messages where the networks between two players let no direct way open.", player, kOpenTime));
        }
    }
}

void WebRtcSession::drop(std::uint32_t player) {
    const auto found = links.find(player);
    if (found == links.end()) {
        return;
    }

    if (found->second.joined && !found->second.closed) {
        events->add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
    }

    found->second.connection.release();
    links.erase(found);
}

// The app hears of the end of a connection that opened as the player who leaves, and only the log says why.
void WebRtcSession::giveUp(std::uint32_t player, Failure::Code code, const std::string& reason) {
    const bool opened = reaches(player);
    drop(player);
    if (opened) {
        core::Log::info("The connection to the player {} ended. {}", player, reason);
        return;
    }

    notices.add({.kind = EventKind::Failed, .player = player, .code = code}, std::as_bytes(std::span(reason)));
}

// Hands the visitor a copy of the events, so events that arrive while it runs wait for the next reading.
void WebRtcSession::receive(core::FunctionRef<void(const Event&)> visitor) {
    releaseClosed();
    notices.swap();
    for (const Entry& entry : notices.reading) {
        const std::span<const std::byte> data = notices.getData(entry);
        const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
        const bool signal = entry.kind == EventKind::Signal;
        visitor(Event{.kind = entry.kind, .player = entry.player, .code = entry.code, .message = signal ? std::string_view() : text, .text = signal ? text : std::string_view()});
    }
}

void WebRtcSession::Entries::add(Entry entry, std::span<const std::byte> data) {
    entry.offset = waitingBytes.size();
    entry.size = data.size();
    waitingBytes.insert(waitingBytes.end(), data.begin(), data.end());
    waiting.push_back(entry);
}

void WebRtcSession::Entries::swap() {
    reading.clear();
    readingBytes.clear();
    std::swap(waiting, reading);
    std::swap(waitingBytes, readingBytes);
}

void WebRtcSession::Entries::clear() noexcept {
    waiting.clear();
    waitingBytes.clear();
}

std::span<const std::byte> WebRtcSession::Entries::getData(const Entry& entry) const noexcept {
    return {readingBytes.data() + entry.offset, entry.size};
}

std::uint64_t WebRtcSession::getMaxMessageSize(Peer::Channel channel) noexcept {
    return channel == Peer::Channel::Unreliable ? kMaxUnreliableSize : kMaxReliableSize;
}

platform::PeerConnectionClient::Channel WebRtcSession::toConnection(Peer::Channel channel) noexcept {
    switch (channel) {
    case Peer::Channel::ReliableOrdered:
        return platform::PeerConnectionClient::Channel::ReliableOrdered;
    case Peer::Channel::ReliableUnordered:
        return platform::PeerConnectionClient::Channel::ReliableUnordered;
    case Peer::Channel::Unreliable:
        return platform::PeerConnectionClient::Channel::Unreliable;
    }

    return platform::PeerConnectionClient::Channel::ReliableOrdered;
}

Peer::Channel WebRtcSession::toPeer(platform::PeerConnectionClient::Channel channel) noexcept {
    switch (channel) {
    case platform::PeerConnectionClient::Channel::ReliableOrdered:
        return Peer::Channel::ReliableOrdered;
    case platform::PeerConnectionClient::Channel::ReliableUnordered:
        return Peer::Channel::ReliableUnordered;
    case platform::PeerConnectionClient::Channel::Unreliable:
        return Peer::Channel::Unreliable;
    }

    return Peer::Channel::ReliableOrdered;
}

// A peer that left connects no more.
WebRtcSession::Link& WebRtcSession::open(std::uint32_t player, std::uint32_t attempt) {
    if (!provider) {
        throw std::logic_error(added ? "The peer of this WebRTC session left the session, so the session connects no more." : "Add the peer of this WebRTC session with \"addPeer\" before it connects.");
    }

    releaseClosed();
    checkConnection(role, localPlayer, player, links.contains(player), links.size());
    Link& link = links[player];
    link.attempt = attempt;
    // clang-format off
    std::function<void(const platform::PeerConnectionsClient::Event&)> report = [this, player](const platform::PeerConnectionsClient::Event& event) {
        hear(player, event);
    };
    // clang-format on
    try {
        link.connection = service.open(configuration, core::ContractCallback::make(std::move(report)));
    } catch (...) {
        links.erase(player);
        throw;
    }

    return link;
}

bool WebRtcSession::reaches(std::uint32_t player) const noexcept {
    const auto found = links.find(player);
    return found != links.end() && found->second.joined && !found->second.closed;
}

WebRtcSession::Link& WebRtcSession::getJoinedLink(std::uint32_t player) {
    const auto found = links.find(player);
    if (found == links.end() || !reaches(player)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", localPlayer, player));
    }

    return found->second;
}

// The connection reports on the frame thread, and a connection that closed reported its last event.
void WebRtcSession::hear(std::uint32_t player, const platform::PeerConnectionsClient::Event& event) {
    Link& link = links.at(player);
    switch (event.kind) {
    case platform::PeerConnectionsClient::EventKind::Signal:
        if (const std::optional<std::string> told = WebRtcSignal::write(event.text, link.attempt, localAddresses)) {
            notices.add({.kind = EventKind::Signal, .player = player}, std::as_bytes(std::span(*told)));
        }

        return;
    case platform::PeerConnectionsClient::EventKind::Opened:
        link.joined = true;
        events->add(Peer::EventKind::Joined, player, Peer::Channel::ReliableOrdered, {});
        return;
    case platform::PeerConnectionsClient::EventKind::Received:
        link.receivedBytes += event.data.size();
        events->add(Peer::EventKind::Received, player, toPeer(event.channel), event.data);
        return;
    case platform::PeerConnectionsClient::EventKind::Measured:
        link.roundTrip = event.roundTrip;
        return;
    case platform::PeerConnectionsClient::EventKind::Failed:
        link.failed = true;
        if (link.joined) {
            core::Log::info("The connection to the player {} ended. {}", player, event.message);
            return;
        }

        notices.add({.kind = EventKind::Failed, .player = player, .code = Failure::readCode(event.code)}, std::as_bytes(std::span(event.message)));
        return;
    case platform::PeerConnectionsClient::EventKind::Closed:
        link.closed = true;
        if (link.joined) {
            events->add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
        } else if (!link.failed) {
            const std::string reason = std::format("The player {} ended the connection before it opened here.", player);
            notices.add({.kind = EventKind::Failed, .player = player}, std::as_bytes(std::span(reason)));
        }

        return;
    }
}

// A connection that closed reported its end from inside its own call, so the session lets it go at its next call.
void WebRtcSession::releaseClosed() {
    // clang-format off
    std::erase_if(links, [](std::pair<const std::uint32_t, Link>& entry) {
        if (!entry.second.closed) {
            return false;
        }

        entry.second.connection.release();
        return true;
    });
    // clang-format on
}

void WebRtcSession::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    Link& link = getJoinedLink(player);
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    link.connection.send(toConnection(channel), data);
    link.sentBytes += data.size();
}

void WebRtcSession::receivePeer(HaylenSink sink) {
    releaseClosed();
    events->read(sink);
}

// The data channels tell no loss, since an unreliable channel drops a message without a word, so the loss stays 0.
Peer::Stats WebRtcSession::getStats(std::uint32_t player) {
    const Link& link = getJoinedLink(player);
    return Peer::Stats{.roundTrip = link.roundTrip, .loss = 0.0F, .sentBytes = link.sentBytes, .receivedBytes = link.receivedBytes};
}

// The player hears the connection close, and this side hears the player leave at once.
void WebRtcSession::disconnect(std::uint32_t player) {
    static_cast<void>(getJoinedLink(player));
    drop(player);
}

// Every player that the peer reaches hears its connection close, and destroying the provider ends the peer, which makes no call after that.
void WebRtcSession::remove() {
    detach();
    events->clear();
    notices.clear();
    provider.reset();
}

void WebRtcSession::detach() noexcept {
    for (auto& [player, link] : links) {
        link.connection.release();
    }

    links.clear();
}

} // namespace haylen::net
