#include "net/LobbyPeer.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "net/LobbyPlace.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::net {

LobbyPeer::LobbyPeer(std::shared_ptr<LobbyConnection> owner, LobbyPlace& value, Peer::Role peerRole, std::shared_ptr<WebRtcSession> directSession) : connection(std::move(owner)), place(&value), placeNumber(value.getNumber()), player(value.getMember()), role(peerRole), session(std::move(directSession)) {}

LobbyPeer::~LobbyPeer() = default;

std::uint32_t LobbyPeer::getLocalPlayer() noexcept {
    return player;
}

PeerClient::Role LobbyPeer::getRole() noexcept {
    return role;
}

std::uint64_t LobbyPeer::getMaxMessageSize(PeerClient::Channel channel) noexcept {
    return connection->getMaxMessageSize(channel);
}

void LobbyPeer::send(std::uint32_t to, PeerClient::Channel channel, std::span<const std::byte> data) {
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    if (isLeaving(to)) {
        return;
    }

    Link& link = getLink(to);
    link.sentBytes += data.size();
    if (link.sendsDirectly && !session->reaches(link.station)) {
        fallBack(link);
    }

    if (channel == Peer::Channel::Unreliable) {
        if (link.sendsDirectly) {
            sendDirectly(link, Kind::Message, channel, 0, data);
        } else {
            relay(link, Kind::Message, channel, 0, data);
        }

        return;
    }

    Stream& stream = channel == Peer::Channel::ReliableOrdered ? link.ordered : link.unordered;
    ++stream.sent;
    if (!link.sendsDirectly) {
        relay(link, Kind::Message, channel, stream.sent, data);
        return;
    }

    stream.kept.push_back({.number = stream.sent, .data = {data.begin(), data.end()}});
    stream.keptBytes += data.size() + kEntryCost;
    if (stream.keptBytes > kMaxKeptBytes) {
        core::Log::warning("The player {} confirmed none of the last {} megabytes of reliable messages, so its connection ended.", to, kMaxKeptBytes / kBytesPerMegabyte);
        disconnect(to);
        return;
    }

    sendDirectly(link, Kind::Message, channel, stream.sent, data);
}

void LobbyPeer::receive(HaylenSink sink) noexcept {
    Reading reading{.sink = sink, .peer = this};
    events.read({.write = &LobbyPeer::forward, .user = &reading});
}

void LobbyPeer::forward(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const Reading& reading = *static_cast<const Reading*>(user);
        reading.peer->followRead(PeerClient::Event::fromC(*static_cast<const HaylenNetPeerEvent*>(item)));
        reading.sink.write(reading.sink.user, item);
    });
    // clang-format on
}

// The one who reads that a player left sends to the connection that follows from then on.
void LobbyPeer::followRead(const Peer::Event& event) {
    if (event.kind != Peer::EventKind::Left) {
        return;
    }

    const auto unread = unreadLeaves.find(event.player);
    if (--unread->second == 0) {
        unreadLeaves.erase(unread);
    }
}

PeerClient::Stats LobbyPeer::getStats(std::uint32_t other) {
    const Link& link = getLink(other);
    Peer::Stats stats{.roundTrip = link.roundTrip, .loss = 0.0F, .sentBytes = link.sentBytes, .receivedBytes = link.receivedBytes, .relayed = !link.sendsDirectly};
    if (link.sendsDirectly && session->reaches(link.station)) {
        const Peer::Stats measured = direct->getStats(link.station);
        stats.roundTrip = measured.roundTrip;
        stats.loss = measured.loss;
    }

    return stats;
}

void LobbyPeer::disconnect(std::uint32_t other) {
    const std::uint32_t closed = getLink(other).station;
    LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::Cut, .place = placeNumber, .station = closed});
    connection->sendWritten();
    leave(closed);
}

// Removing the peer destroys this object, so the connection stays alive in a local until the removal returns.
void LobbyPeer::release() noexcept {
    const std::shared_ptr<LobbyConnection> held = connection;
    held->removePeer(*this);
}

void LobbyPeer::open(std::uint32_t value) {
    station = value;
    if (session) {
        direct.emplace(session->addPeer(Peer::Role::Member, station));
    }
}

// A player may open its peer while the answer to this one is still on its way, which then names it again. The lower station offers the direct connection, so the two sides never offer at once.
void LobbyPeer::join(std::uint32_t other, std::uint32_t otherPlayer) {
    if (station == 0) {
        return;
    }

    links.insert_or_assign(otherPlayer, Link{.station = other});
    events.add(Peer::EventKind::Joined, otherPlayer, Peer::Channel::ReliableOrdered, {});
    if (station < other) {
        connectDirectly(other, std::nullopt);
    }
}

void LobbyPeer::leave(std::uint32_t other) {
    const auto found = findStation(other);
    if (found == links.end()) {
        return;
    }

    const std::uint32_t left = found->first;
    links.erase(found);
    if (session && session->reaches(other)) {
        direct->disconnect(other);
    }

    addLeave(left);
}

// A signal may arrive after the station closed or after its connection ended, where no direct connection opens any more.
void LobbyPeer::signal(std::uint32_t other, std::string_view text) {
    const auto found = findStation(other);
    if (found != links.end() && !found->second.fellBack) {
        connectDirectly(other, text);
    }
}

// A connection that does not open leaves the player on the way through the server, so the failure is a line of the log and no error of the app.
void LobbyPeer::connectDirectly(std::uint32_t other, std::optional<std::string_view> text) {
    if (!session) {
        return;
    }

    try {
        if (text) {
            session->signal(other, *text);
        } else {
            session->connect(other);
        }
    } catch (const std::exception& error) {
        core::Log::info("A player of the lobby stays connected through the lobby server, since its direct connection did not open: {}", error.what());
    }
}

void LobbyPeer::hear(std::uint32_t other, Peer::Channel channel, std::span<const std::byte> data) {
    const auto found = findStation(other);
    if (found != links.end() && !read(found->first, found->second, channel, data)) {
        disconnect(found->first);
    }
}

// Another member wrote the bytes, whichever way they came, so one that breaks the form loses its connection to this player.
bool LobbyPeer::read(std::uint32_t other, Link& link, Peer::Channel channel, std::span<const std::byte> data) {
    try {
        core::ByteReader reader(data);
        const std::uint64_t mark = reader.readVarint();
        const auto kind = static_cast<Kind>(mark & ((1U << kKindBits) - 1));
        if (kind == Kind::Confirmation) {
            confirm(link.ordered, reader.readVarint());
            confirm(link.unordered, reader.readVarint());
            return true;
        }

        const std::span<const std::byte> content = reader.readBytes(reader.getRemaining());
        switch (kind) {
        case Kind::Message:
            return take(other, link, channel, mark >> kKindBits, content);
        case Kind::Fallback:
            if (!link.fellBack) {
                fallBack(link);
            }

            return true;
        case Kind::Ping:
            relay(link, Kind::Pong, Peer::Channel::Unreliable, 0, content);
            return true;
        case Kind::Pong:
            link.roundTrip = std::max(0.0, updatedAt - core::ByteReader(content).readDouble());
            return true;
        default:
            return false;
        }
    } catch (const std::invalid_argument&) {
        return false;
    }
}

// A message that comes twice went directly and then again through the server.
bool LobbyPeer::take(std::uint32_t other, Link& link, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> content) {
    if (channel == Peer::Channel::Unreliable) {
        deliver(other, link, channel, content);
        return true;
    }

    const bool inOrder = channel == Peer::Channel::ReliableOrdered;
    Stream& stream = inOrder ? link.ordered : link.unordered;
    if (number <= stream.arrived || stream.ahead.contains(number)) {
        return true;
    }

    const bool next = number == stream.arrived + 1;
    if (next || !inOrder) {
        deliver(other, link, channel, content);
    }

    if (!next) {
        const std::vector<std::byte>& held = stream.ahead.emplace(number, inOrder ? std::vector<std::byte>(content.begin(), content.end()) : std::vector<std::byte>()).first->second;
        stream.aheadBytes += held.size() + kEntryCost;
        if (stream.aheadBytes > kMaxAheadBytes) {
            core::Log::warning("The player {} sent {} megabytes of reliable messages after one that never arrived, so its connection ended.", other, kMaxAheadBytes / kBytesPerMegabyte);
            return false;
        }

        return true;
    }

    ++stream.arrived;
    while (!stream.ahead.empty() && stream.ahead.begin()->first == stream.arrived + 1) {
        const std::vector<std::byte> held = std::move(stream.ahead.extract(stream.ahead.begin()).mapped());
        stream.aheadBytes -= held.size() + kEntryCost;
        ++stream.arrived;
        if (inOrder) {
            deliver(other, link, channel, held);
        }
    }

    return true;
}

void LobbyPeer::confirm(Stream& stream, std::uint64_t arrived) {
    while (!stream.kept.empty() && stream.kept.front().number <= arrived) {
        stream.keptBytes -= stream.kept.front().data.size() + kEntryCost;
        stream.kept.pop_front();
    }
}

void LobbyPeer::update(double now) {
    updatedAt = now;
    if (direct) {
        // clang-format off
        session->receive([this](const WebRtcSession::Event& event) {
            if (event.kind == WebRtcSession::EventKind::Failed) {
                core::Log::info("A player of the lobby stays connected through the lobby server, since its direct connection did not open or ended: {}", event.text);
                return;
            }

            LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::Signal, .place = placeNumber, .station = event.player, .text = std::string(event.text)});
            connection->sendWritten();
        });
        direct->receive([this](const Peer::Event& event) {
            hearSession(event);
        });
        // clang-format on
    }

    for (auto& [other, link] : links) {
        measure(link, now);
        sendConfirmation(link, now);
    }
}

// The direct connection measures its own round trip.
void LobbyPeer::measure(Link& link, double now) {
    if (link.sendsDirectly || now - link.pingedAt < kPingInterval) {
        return;
    }

    link.pingedAt = now;
    core::ByteWriter time;
    time.writeDouble(now);
    relay(link, Kind::Ping, Peer::Channel::Unreliable, 0, time.getBytes());
}

// Only what went directly waits for a confirmation, since the server loses nothing.
void LobbyPeer::sendConfirmation(Link& link, double now) {
    const bool news = link.ordered.arrived != link.ordered.confirmed || link.unordered.arrived != link.unordered.confirmed;
    if (!news || now - link.confirmedAt < kConfirmationInterval || !session || !session->reaches(link.station)) {
        return;
    }

    link.confirmedAt = now;
    link.ordered.confirmed = link.ordered.arrived;
    link.unordered.confirmed = link.unordered.arrived;
    core::ByteWriter counts;
    counts.writeVarint(link.ordered.arrived);
    counts.writeVarint(link.unordered.arrived);
    sendDirectly(link, Kind::Confirmation, Peer::Channel::ReliableUnordered, 0, counts.getBytes());
}

// The session names the players by their stations. A direct connection that opens after its player left or fell back is of no use.
void LobbyPeer::hearSession(const Peer::Event& event) {
    const auto found = findStation(event.player);
    if (found == links.end() || found->second.fellBack) {
        if (event.kind == Peer::EventKind::Joined && session->reaches(event.player)) {
            direct->disconnect(event.player);
        }

        return;
    }

    auto& [other, link] = *found;
    switch (event.kind) {
    case Peer::EventKind::Joined:
        link.sendsDirectly = true;
        return;
    case Peer::EventKind::Left:
        fallBack(link);
        return;
    case Peer::EventKind::Received:
        if (!read(other, link, event.channel, event.data)) {
            disconnect(other);
        }

        return;
    }
}

// The other side may not have noticed yet that the connection ended, so it hears it through the server.
void LobbyPeer::fallBack(Link& link) {
    link.sendsDirectly = false;
    link.fellBack = true;
    if (session && session->reaches(link.station)) {
        direct->disconnect(link.station);
    }

    relay(link, Kind::Fallback, Peer::Channel::ReliableOrdered, 0, {});
    for (const KeptMessage& message : link.ordered.kept) {
        relay(link, Kind::Message, Peer::Channel::ReliableOrdered, message.number, message.data);
    }

    for (const KeptMessage& message : link.unordered.kept) {
        relay(link, Kind::Message, Peer::Channel::ReliableUnordered, message.number, message.data);
    }

    link.ordered.kept.clear();
    link.ordered.keptBytes = 0;
    link.unordered.kept.clear();
    link.unordered.keptBytes = 0;
}

void LobbyPeer::end() {
    place = nullptr;
    while (!links.empty()) {
        const std::uint32_t left = links.begin()->first;
        links.erase(links.begin());
        addLeave(left);
    }

    direct.reset();
    session.reset();
}

void LobbyPeer::addLeave(std::uint32_t other) {
    ++unreadLeaves[other];
    events.add(Peer::EventKind::Left, other, Peer::Channel::ReliableOrdered, {});
}

void LobbyPeer::writeHeader(Kind kind, std::uint64_t number) {
    header.clear();
    header.writeVarint((number << kKindBits) | static_cast<std::uint64_t>(kind));
}

void LobbyPeer::relay(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data) {
    writeHeader(kind, number);
    connection->relay(placeNumber, link.station, channel, header.getBytes(), data);
}

void LobbyPeer::sendDirectly(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data) {
    writeHeader(kind, number);
    header.writeBytes(data);
    direct->send(link.station, channel, header.getBytes());
}

void LobbyPeer::deliver(std::uint32_t other, Link& link, Peer::Channel channel, std::span<const std::byte> data) {
    link.receivedBytes += data.size();
    events.add(Peer::EventKind::Received, other, channel, data);
}

std::map<std::uint32_t, LobbyPeer::Link>::iterator LobbyPeer::findStation(std::uint32_t other) noexcept {
    return std::ranges::find_if(links, [other](const auto& entry) { return entry.second.station == other; });
}

bool LobbyPeer::isLeaving(std::uint32_t other) const noexcept {
    return unreadLeaves.contains(other);
}

LobbyPeer::Link& LobbyPeer::getLink(std::uint32_t other) {
    const auto found = links.find(other);
    if (found == links.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", player, other));
    }

    return found->second;
}

} // namespace haylen::net
