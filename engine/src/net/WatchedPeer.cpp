#include "net/WatchedPeer.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::net {

WatchedPeer::WatchedPeer(std::shared_ptr<PeerWatch> followed, Peer peer, std::uint64_t seed, const Bounds& bounds, Ownership kind) : watch(std::move(followed)), inner(std::move(peer)), ownership(kind), inbound(seed), outbound(seed + 1) {
    const std::string_view gone = ownership == Ownership::Borrowed ? "Nobody shares this peer anymore, so it sends nothing more." : "The transport of the peer left the app, so the peer sends nothing more.";
    transportEnding = core::ScopedConnection(bounds.transport.onEnd([this, gone] { end(gone); }));
    ownerEnding = core::ScopedConnection(bounds.owner.onEnd([this] { end("The owner of the peer ended, so the peer sends nothing more."); }));
}

WatchedPeer::~WatchedPeer() {
    letGo();
}

void WatchedPeer::letGo() noexcept {
    if (ownership == Ownership::Borrowed) {
        static_cast<void>(inner.take());
    }

    inner = Peer(PeerClient());
}

// The peer of the transport goes while its provider lives, so what it still held and what waits on the simulated network become ready for the reader, followed by the leave of every player that is there after it. What the app sent and the simulated network still held is lost. The events of a borrowed peer stay with the one who keeps it.
void WatchedPeer::end(std::string_view reason) {
    if (closed) {
        return;
    }

    std::set<std::uint32_t> players;
    for (const auto& [player, link] : links) {
        if (link.isConnected()) {
            players.insert(player);
        }
    }

    // clang-format off
    inbound.take(std::numeric_limits<double>::infinity(), [this, &players](const DelayLine::Packet& packet, std::span<const std::byte> data) {
        makeReady(players, packet.kind, packet.from, packet.channel, data, packet.held);
    });
    if (ownership == Ownership::Owned) {
        inner.receive([this, &players](const Peer::Event& event) {
            const std::span<const std::byte> data = event.kind == Peer::EventKind::Joined ? std::as_bytes(std::span(event.address)) : event.data;
            makeReady(players, event.kind, event.player, event.channel, data, event.mayReturn || event.returned);
        });
    }
    // clang-format on

    for (const std::uint32_t player : players) {
        ready.add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
    }

    Closed last{.reason = reason, .localPlayer = inner.getLocalPlayer(), .role = inner.getRole()};
    for (std::size_t channel = 0; channel < last.maxMessageSizes.size(); ++channel) {
        last.maxMessageSizes[channel] = inner.getMaxMessageSize(static_cast<Peer::Channel>(channel));
    }

    closed = last;
    outbound.clear();
    letGo();
}

void WatchedPeer::makeReady(std::set<std::uint32_t>& players, PeerClient::EventKind kind, std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data, bool held) {
    if (kind == PeerClient::EventKind::Joined) {
        players.insert(player);
    } else if (kind == PeerClient::EventKind::Left) {
        players.erase(player);
    }

    ready.add(kind, player, channel, data, held);
}

std::uint32_t WatchedPeer::getLocalPlayer() noexcept {
    return closed ? closed->localPlayer : inner.getLocalPlayer();
}

PeerClient::Role WatchedPeer::getRole() noexcept {
    return closed ? closed->role : inner.getRole();
}

std::uint64_t WatchedPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return closed ? closed->maxMessageSizes[static_cast<std::size_t>(channel)] : inner.getMaxMessageSize(channel);
}

bool WatchedPeer::isSimulating() const noexcept {
    return hasWaiting() || (!carrier && watch->getConditions() != NetworkConditions());
}

// A message that waits is refused at once for the reasons that its transport refuses it for.
void WatchedPeer::send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) {
    if (closed) {
        throw Failure::makeError(Failure::Code::NotOpen, std::string(closed->reason));
    }

    if (!isSimulating()) {
        if (isCounted(player)) {
            carry(player, channel, data);
        } else {
            inner.send(player, channel, data);
        }
    } else {
        const bool reached = findStats(player).has_value();
        const std::uint64_t largest = inner.getMaxMessageSize(channel);
        if (data.size() > largest) {
            throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
        }

        if (reached) {
            if (const std::optional<double> arrival = outbound.schedule(watch->getConditions(), watch->getTime(), channel, data.size(), links[player].outgoing)) {
                outbound.add({.arrival = *arrival, .to = player, .kind = Peer::EventKind::Received, .channel = channel}, data);
            }
        }
    }

    for (const Recording& recording : recordings) {
        if (recording.writer) {
            recording.writer->addSent(watch->getTime(), player, channel, data);
        }
    }
}

void WatchedPeer::flush() {
    if (outbound.empty()) {
        return;
    }

    crowded.clear();
    // clang-format off
    outbound.take(watch->getTime(), [this](const DelayLine::Packet& packet, std::span<const std::byte> data) {
        const bool waits = std::ranges::find(crowded, packet.to) != crowded.end() && packet.channel != Peer::Channel::Unreliable;
        if (waits || !deliver(packet, data)) {
            crowded.push_back(packet.to);
            outbound.add({.arrival = packet.arrival, .to = packet.to, .kind = packet.kind, .channel = packet.channel}, data);
        }
    });
    // clang-format on
}

// The app sent the message long ago, so one that the transport has no room for yet waits for the next frame with the ones behind it.
bool WatchedPeer::deliver(const DelayLine::Packet& packet, std::span<const std::byte> data) const {
    try {
        carry(packet.to, packet.channel, data);
        return true;
    } catch (const core::ContractError& error) {
        if (!Failure::hasCode(error, Failure::Code::Busy)) {
            throw;
        }

        return false;
    }
}

// A message to a player that left while it waited is lost, as one that a real network still carries is.
void WatchedPeer::carry(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) const {
    try {
        inner.send(player, channel, data);
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }
    }
}

// The app takes the events of a call as one list, so a player whose leave the last call handed over counts until this one.
void WatchedPeer::receive(HaylenSink events) noexcept {
    for (const std::uint32_t player : leavers) {
        forget(player);
    }

    leavers.clear();
    Reading reading{.peer = *this, .events = events};
    const HaylenSink sink{.write = &WatchedPeer::forward, .user = &reading};
    if (closed) {
        ready.read(sink);
        return;
    }

    if (!isSimulating()) {
        inner.getClient().receive(sink);
        return;
    }

    inner.receive([this](const Peer::Event& event) { hold(event); });
    // clang-format off
    inbound.take(watch->getTime(), [this](const DelayLine::Packet& packet, std::span<const std::byte> data) {
        ready.add(packet.kind, packet.from, packet.channel, data, packet.held);
    });
    // clang-format on
    ready.read(sink);
}

void WatchedPeer::forward(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const Reading& reading = *static_cast<const Reading*>(user);
        reading.peer.hear(core::ContractStruct::read<PeerClient::Event>(item));
        reading.events.write(reading.events.user, item);
    });
    // clang-format on
}

void WatchedPeer::hear(const PeerClient::Event& event) {
    if (event.kind == PeerClient::EventKind::Joined) {
        forget(event.player);
        links[event.player].joined = true;
    } else if (event.kind == PeerClient::EventKind::Left) {
        links[event.player].left = true;
        leavers.push_back(event.player);
    }

    for (const Recording& recording : recordings) {
        if (recording.writer) {
            recording.writer->addEvent(watch->getTime(), event);
        }
    }
}

// The link of a player that left stays only while the player joins again, on the simulated network or for the app.
void WatchedPeer::forget(std::uint32_t player) {
    const auto found = links.find(player);
    if (found == links.end() || !found->second.left) {
        return;
    }

    const Link last = found->second;
    links.erase(found);
    if (last.opened > watch->getTime()) {
        links.emplace(player, Link{.opened = last.opened, .lastArrival = last.lastArrival});
    }
}

// Puts an event of the transport on its way. A join comes before every message of its player and a leave after all of them, as the transport handed them over.
void WatchedPeer::hold(const PeerClient::Event& event) {
    const double now = watch->getTime();
    const NetworkConditions& conditions = watch->getConditions();
    Link& link = links[event.player];
    if (event.kind != PeerClient::EventKind::Received) {
        const double arrival = std::max(now + conditions.latency, link.lastArrival);
        link.opened = arrival;
        link.lastArrival = arrival;
        inbound.add({.arrival = arrival, .from = event.player, .kind = event.kind, .held = event.mayReturn || event.returned}, std::as_bytes(std::span(event.address)));
        return;
    }

    const std::optional<double> drawn = inbound.schedule(conditions, now, event.channel, event.data.size(), link.incoming);
    if (!drawn) {
        return;
    }

    const double arrival = std::max(*drawn, link.opened);
    link.lastArrival = std::max(link.lastArrival, arrival);
    inbound.add({.arrival = arrival, .from = event.player, .kind = event.kind, .channel = event.channel}, event.data);
}

bool WatchedPeer::isCounted(std::uint32_t player) const noexcept {
    const auto found = links.find(player);
    return found != links.end() && found->second.joined;
}

// The figures of the transport, or nothing for a player that it lost, or that went with it, while the news of it still waits for the app. A player that the app never heard join, or heard leave, is refused as the transport refuses it.
std::optional<PeerClient::Stats> WatchedPeer::findStats(std::uint32_t player) {
    if (closed) {
        if (!isCounted(player)) {
            throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", closed->localPlayer, player));
        }

        return std::nullopt;
    }

    try {
        return inner.getStats(player);
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND || !isCounted(player)) {
            throw;
        }

        return std::nullopt;
    }
}

PeerClient::Stats WatchedPeer::getStats(std::uint32_t player) {
    const std::optional<PeerClient::Stats> known = findStats(player);
    PeerClient::Stats stats = known ? *known : links.at(player).stats;
    addSimulated(stats);
    return stats;
}

void WatchedPeer::addSimulated(PeerClient::Stats& stats) const noexcept {
    if (carrier) {
        return;
    }

    const NetworkConditions& conditions = watch->getConditions();
    stats.roundTrip += 2.0 * conditions.latency + conditions.jitter;
    stats.loss = 1.0F - (1.0F - stats.loss) * (1.0F - conditions.loss);
}

// A player that left while the news of it still waits needs no other end.
void WatchedPeer::disconnect(std::uint32_t player) {
    if (findStats(player)) {
        inner.disconnect(player);
    }

    inbound.discardMessages(player);
    outbound.discardMessages(player);
}

// Removing the peer destroys this object, so the watch stays alive in a local until the removal returns.
void WatchedPeer::release() noexcept {
    const std::shared_ptr<PeerWatch> held = watch;
    alive.end();
    endRecording(PeerWatch::Recorder::App);
    endRecording(PeerWatch::Recorder::Tools);
    held->remove(*this);
}

double WatchedPeer::smooth(double last, double value) noexcept {
    return last + (value - last) * 0.25;
}

// A player that left without the app having read so keeps its last figures.
void WatchedPeer::measure(double seconds) {
    for (auto& [player, link] : links) {
        if (!link.isConnected()) {
            continue;
        }

        const std::optional<PeerClient::Stats> found = findStats(player);
        if (!found) {
            continue;
        }

        // The counters of a player that left and joined again start over before the app reads so.
        const PeerClient::Stats& stats = *found;
        if (link.measured && stats.sentBytes >= link.stats.sentBytes && stats.receivedBytes >= link.stats.receivedBytes) {
            link.sentRate = smooth(link.sentRate, static_cast<double>(stats.sentBytes - link.stats.sentBytes) / seconds);
            link.receivedRate = smooth(link.receivedRate, static_cast<double>(stats.receivedBytes - link.stats.receivedBytes) / seconds);
            link.jitter = smooth(link.jitter, std::abs(stats.roundTrip - link.stats.roundTrip));
        }

        link.stats = stats;
        link.measured = true;
    }
}

void WatchedPeer::readConnections(std::vector<PeerWatch::Connection>& connections) {
    for (const auto& [player, link] : links) {
        if (!link.isConnected()) {
            continue;
        }

        PeerWatch::Connection connection{.localPlayer = getLocalPlayer(), .role = getRole(), .player = player, .stats = link.stats, .jitter = link.jitter, .sentRate = link.sentRate, .receivedRate = link.receivedRate};
        addSimulated(connection.stats);
        connection.jitter += watch->getConditions().jitter;
        connections.push_back(connection);
    }
}

void WatchedPeer::startRecording(PeerWatch::Recorder recorder, std::size_t maxBytes, PeerWatch::RecordingEnded ended) {
    Recording& recording = recordings[static_cast<std::size_t>(recorder)];
    if (recording.writer) {
        throw std::logic_error("This peer records already. Stop its recording before another one starts.");
    }

    const double now = watch->getTime();
    recording = {.writer = std::make_unique<MatchRecorder>(now, maxBytes), .ended = std::move(ended)};
    for (const auto& [player, link] : links) {
        if (link.isConnected()) {
            recording.writer->addEvent(now, {.kind = Peer::EventKind::Joined, .player = player});
        }
    }
}

std::vector<std::byte> WatchedPeer::stopRecording() {
    Recording& recording = recordings[static_cast<std::size_t>(PeerWatch::Recorder::App)];
    if (!recording.writer) {
        throw std::logic_error("This peer records nothing. Start a recording before it stops.");
    }

    return finish(recording);
}

void WatchedPeer::endRecording(PeerWatch::Recorder recorder) {
    Recording& recording = recordings[static_cast<std::size_t>(recorder)];
    if (!recording.writer) {
        return;
    }

    std::vector<std::byte> bytes = finish(recording);
    if (recording.ended) {
        watch->endedRecordings.push_back({.localPlayer = getLocalPlayer(), .recording = std::move(bytes), .receiver = std::move(recording.ended)});
    }
}

std::vector<std::byte> WatchedPeer::finish(Recording& recording) {
    const std::unique_ptr<MatchRecorder> ended = std::move(recording.writer);
    return ended->finish(watch->getTime(), {.localPlayer = getLocalPlayer(), .role = getRole(), .maxReliableSize = getMaxMessageSize(Peer::Channel::ReliableOrdered), .maxUnreliableSize = getMaxMessageSize(Peer::Channel::Unreliable)});
}

} // namespace haylen::net
