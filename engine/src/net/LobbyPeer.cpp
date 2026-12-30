#include "net/LobbyPeer.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <set>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "net/LobbyPlace.hpp"
#include "net/LobbyProtocol.hpp"

namespace haylen::net {

LobbyPeer::LobbyPeer(std::shared_ptr<LobbyConnection> owner, LobbyPlace& value, Peer::Role peerRole, std::shared_ptr<DirectSession> udp, std::shared_ptr<WebRtcSession> browser) : connection(std::move(owner)), place(&value), placeNumber(value.getNumber()), player(value.getMember()), role(peerRole), webRtc(std::move(browser)), ways{Way{.bit = LobbyProtocol::kUdpWay, .session = std::move(udp), .peer = std::nullopt}, Way{.bit = LobbyProtocol::kWebRtcWay, .session = webRtc, .peer = std::nullopt}} {}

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
    if (link.sendsDirectly && !reachesDirectly(link)) {
        fallBack(to, link);
        if (isLeaving(to)) {
            return;
        }
    }

    if (channel == Peer::Channel::Unreliable) {
        if (link.sendsDirectly) {
            sendDirectly(link, Kind::Message, channel, 0, data);
        } else if (!link.settling) {
            relay(link, Kind::Message, channel, 0, data);
        }
    } else {
        sendReliable(link, channel, data);
    }

    link.sentBytes += data.size();
    if (link.ordered.keptBytes + link.unordered.keptBytes > kMaxKeptBytes) {
        core::Log::warning("The player {} confirmed none of the last {} megabytes of reliable messages, so its connection ended.", to, kMaxKeptBytes / kBytesPerMegabyte);
        disconnect(to);
    }
}

// A message that finds no room takes no number, since the other side would wait for it forever. One that waits for the answer to a connection opened again stays with those that went directly, which go through the server then.
void LobbyPeer::sendReliable(Link& link, Peer::Channel channel, std::span<const std::byte> data) {
    Stream& stream = channel == Peer::Channel::ReliableOrdered ? link.ordered : link.unordered;
    const std::uint64_t number = stream.sent + 1;
    if (link.sendsDirectly || link.settling) {
        if (link.sendsDirectly) {
            sendDirectly(link, Kind::Message, channel, number, data);
        }

        stream.kept.push_back({.number = number, .data = {data.begin(), data.end()}});
        stream.keptBytes += data.size() + kEntryCost;
    } else {
        connection->requireRoom();
        relay(link, Kind::Message, channel, number, data);
    }

    stream.sent = number;
}

void LobbyPeer::receive(HaylenSink sink) noexcept {
    Reading reading{.sink = sink, .peer = this};
    events.read({.write = &LobbyPeer::forward, .user = &reading});
}

void LobbyPeer::forward(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const Reading& reading = *static_cast<const Reading*>(user);
        reading.peer->followRead(core::ContractStruct::read<PeerClient::Event>(item));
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
    if (link.sendsDirectly && reachesDirectly(link)) {
        const Peer::Stats measured = link.way->peer->getStats(link.station);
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
    for (Way& way : ways) {
        if (way.session) {
            way.peer.emplace(way.session->addPeer(Peer::Role::Member, station));
        }
    }
}

std::uint32_t LobbyPeer::getWays() const noexcept {
    std::uint32_t offered = 0;
    for (const Way& way : ways) {
        offered |= way.session ? way.bit : 0;
    }

    return offered;
}

// A player may open its peer while the answer to this one is still on its way, which then names it again.
void LobbyPeer::join(const LobbyProtocol::Message& opened) {
    if (station == 0) {
        return;
    }

    if (!opened.again) {
        addLink(opened.member, opened.station, opened.ways, opened.epoch);
        return;
    }

    // The player opened another peer meanwhile, so the connection to the earlier one is over.
    auto found = links.find(opened.member);
    if (found != links.end() && found->second.station != opened.station) {
        endLink(opened.member, false);
        found = links.end();
    }

    const bool kept = found != links.end();
    if (kept) {
        found->second.epoch = opened.epoch;
        found->second.away = false;
        found->second.settling = true;
    } else {
        openings.insert_or_assign(opened.station, Opening{.player = opened.member, .epoch = opened.epoch, .ways = opened.ways});
    }

    tellReopened(opened.station, opened.epoch, kept);
}

// Both sides know the ways of each other, so they take the same one, and the lower station offers the direct connection, so the two never offer at once.
void LobbyPeer::addLink(std::uint32_t other, std::uint32_t otherStation, std::uint32_t otherWays, std::uint32_t epoch) {
    const auto shared = std::ranges::find_if(ways, [otherWays](const Way& way) { return way.session && (way.bit & otherWays) != 0; });
    const Link& link = links.insert_or_assign(other, Link{.station = otherStation, .ways = otherWays, .way = shared != ways.end() ? &*shared : nullptr, .epoch = epoch}).first->second;
    reached = true;
    events.addJoin(other, {}, awaited.erase(otherStation) != 0);
    if (station < otherStation) {
        connectDirectly(link, std::nullopt);
    }
}

void LobbyPeer::tellReopened(std::uint32_t otherStation, std::uint32_t epoch, bool kept) {
    header.clear();
    header.writeVarint(epoch);
    writeMark(Kind::Reopened, 0);
    const std::array<std::byte, 1> answer{static_cast<std::byte>(kept ? 1 : 0)};
    connection->relay(placeNumber, otherStation, Peer::Channel::ReliableOrdered, header.getBytes(), answer);
}

// Two sides that both kept the connection go on where they were. Whoever kept it alone hears the player leave and join again, as the other side did.
void LobbyPeer::hearReopened(std::uint32_t otherStation, std::uint32_t epoch, core::ByteReader& reader) {
    const bool otherKept = reader.readInteger<std::uint8_t>() != 0;
    if (const auto opening = openings.find(otherStation); opening != openings.end()) {
        const Opening opened = opening->second;
        openings.erase(opening);
        addLink(opened.player, otherStation, opened.ways, epoch);
        readEarly(otherStation, epoch);
        return;
    }

    const auto found = findStation(otherStation);
    if (otherKept) {
        found->second.settling = false;
        if (found->second.fellBack) {
            relayKept(found->second);
        }
    } else {
        const std::uint32_t other = found->first;
        const std::uint32_t otherWays = found->second.ways;
        endLink(other, true);
        addLink(other, otherStation, otherWays, epoch);
    }

    readEarly(otherStation, epoch);
}

void LobbyPeer::readEarly(std::uint32_t otherStation, std::uint32_t epoch) {
    for (const EarlyMessage& message : std::exchange(early, {})) {
        if (message.station != otherStation) {
            early.push_back(message);
            continue;
        }

        earlyBytes -= message.data.size() + kEntryCost;
        const auto found = findStation(otherStation);
        if (message.epoch == epoch && found != links.end() && !read(found->first, found->second, message.channel, message.data)) {
            disconnect(found->first);
        }
    }
}

void LobbyPeer::leave(std::uint32_t other) {
    openings.erase(other);
    endAwaited([other](std::uint32_t otherStation, std::uint32_t) { return otherStation == other; });
    if (const auto found = findStation(other); found != links.end()) {
        endLink(found->first, false);
    }
}

void LobbyPeer::endLink(std::uint32_t other, bool mayReturn) {
    const Link& link = links.at(other);
    if (reachesDirectly(link)) {
        link.way->peer->disconnect(link.station);
    }

    if (mayReturn) {
        awaited.insert_or_assign(link.station, other);
    }

    links.erase(other);
    addLeave(other, mayReturn);
}

// A direct connection that both sides use goes on without the server. One that only starts to open needs the signals that the server carries.
void LobbyPeer::keepDirect(std::uint32_t other) {
    Link& link = links.at(other);
    if (link.sendsDirectly && reachesDirectly(link)) {
        link.away = true;
        link.settling = false;
    } else {
        endLink(other, place != nullptr);
    }
}

std::vector<std::uint32_t> LobbyPeer::getPlayers() const {
    std::vector<std::uint32_t> players;
    players.reserve(links.size());
    for (const auto& [other, link] : links) {
        players.push_back(other);
    }

    return players;
}

void LobbyPeer::loseServer() {
    openings.clear();
    early.clear();
    earlyBytes = 0;
    for (const std::uint32_t other : getPlayers()) {
        keepDirect(other);
    }
}

void LobbyPeer::loseMember(std::uint32_t other) {
    std::erase_if(openings, [other](const auto& entry) { return entry.second.player == other; });
    if (links.contains(other)) {
        keepDirect(other);
    }
}

void LobbyPeer::endUntold(core::FunctionRef<bool(std::uint32_t)> isAway) {
    for (const std::uint32_t other : getPlayers()) {
        if (links.at(other).away && !isAway(other)) {
            endLink(other, false);
        }
    }

    endAwaited([this, isAway](std::uint32_t otherStation, std::uint32_t other) { return !openings.contains(otherStation) && !isAway(other); });
}

// A player that was expected back and is gone for good leaves once more, unless it reaches this one again already.
void LobbyPeer::endAwaited(core::FunctionRef<bool(std::uint32_t station, std::uint32_t other)> isGone) {
    std::set<std::uint32_t> gone;
    for (auto entry = awaited.begin(); entry != awaited.end();) {
        if (!isGone(entry->first, entry->second)) {
            ++entry;
            continue;
        }

        if (!links.contains(entry->second)) {
            gone.insert(entry->second);
        }

        entry = awaited.erase(entry);
    }

    for (const std::uint32_t other : gone) {
        addLeave(other, false);
    }
}

void LobbyPeer::detach() {
    place = nullptr;
    endAwaited([](std::uint32_t, std::uint32_t) { return true; });
    loseServer();
    if (role == Peer::Role::Client && !reached) {
        addLeave(kNoPlayer, false);
    }
}

// A signal may arrive after the station closed or after its connection ended, where no direct connection opens any more.
void LobbyPeer::signal(std::uint32_t other, std::string_view text) {
    const auto found = findStation(other);
    if (found != links.end() && !found->second.fellBack) {
        connectDirectly(found->second, text);
    }
}

// A connection that does not open leaves the player on the way through the server, so the failure is a line of the log and no error of the app.
void LobbyPeer::connectDirectly(const Link& link, std::optional<std::string_view> text) {
    if (link.way == nullptr) {
        return;
    }

    try {
        if (text) {
            link.way->session->signal(link.station, *text);
        } else {
            link.way->session->connect(link.station);
        }
    } catch (const std::exception& error) {
        core::Log::info("A player of the lobby stays connected through the lobby server, since its direct connection did not open: {}", core::ExceptionText::describe(error));
    }
}

bool LobbyPeer::reachesDirectly(const Link& link) noexcept {
    return link.way != nullptr && link.way->session->reaches(link.station);
}

void LobbyPeer::hear(std::uint32_t other, Peer::Channel channel, std::span<const std::byte> data) {
    if (readRelayed(other, channel, data)) {
        return;
    }

    if (const auto found = findStation(other); found != links.end()) {
        disconnect(found->first);
    }
}

// Another member wrote the bytes. What belongs to an earlier connection of the two players is over, and what overtook the answer to a new one waits for it.
bool LobbyPeer::readRelayed(std::uint32_t otherStation, Peer::Channel channel, std::span<const std::byte> data) {
    const auto opening = openings.find(otherStation);
    const auto found = findStation(otherStation);
    if (opening == openings.end() && found == links.end()) {
        return true;
    }

    try {
        core::ByteReader reader(data);
        const auto epoch = reader.readVarint();
        if (epoch != (opening != openings.end() ? opening->second.epoch : found->second.epoch)) {
            return true;
        }

        const std::span<const std::byte> message = reader.readBytes(reader.getRemaining());
        if (opening == openings.end() && !found->second.settling) {
            return read(found->first, found->second, channel, message);
        }

        core::ByteReader answer(message);
        if (static_cast<Kind>(answer.readVarint()) == Kind::Reopened) {
            hearReopened(otherStation, static_cast<std::uint32_t>(epoch), answer);
            return true;
        }

        if (channel != Peer::Channel::Unreliable) {
            early.push_back({.station = otherStation, .epoch = static_cast<std::uint32_t>(epoch), .channel = channel, .data = {message.begin(), message.end()}});
            earlyBytes += message.size() + kEntryCost;
        }

        return earlyBytes <= kMaxAheadBytes;
    } catch (const std::invalid_argument&) {
        return false;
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
                fallBack(other, link);
            }

            return true;
        case Kind::Ping:
            answerPing(link, content);
            return true;
        case Kind::Pong: {
            const double pingedAt = readTime(content);
            if (pingedAt >= 0.0 && pingedAt <= updatedAt) {
                link.roundTrip = updatedAt - pingedAt;
                return true;
            }

            return false;
        }
        default:
            return false;
        }
    } catch (const std::invalid_argument&) {
        return false;
    }
}

// The answer goes through the server at the cost of this player, so one that asks more often than a player does gets none.
void LobbyPeer::answerPing(Link& link, std::span<const std::byte> content) {
    static_cast<void>(readTime(content));
    if (updatedAt - link.answeredAt < kPingInterval / 2.0) {
        return;
    }

    link.answeredAt = updatedAt;
    relay(link, Kind::Pong, Peer::Channel::Unreliable, 0, content);
}

double LobbyPeer::readTime(std::span<const std::byte> content) {
    core::ByteReader reader(content);
    const double time = reader.readDouble();
    if (reader.getRemaining() > 0) {
        throw std::invalid_argument("A ping of a lobby holds more than its time.");
    }

    return time;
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
    if (webRtc) {
        webRtc->update(now);
    }

    for (Way& way : ways) {
        if (way.peer) {
            listen(way);
        }
    }

    for (auto& [other, link] : links) {
        measure(link, now);
        sendConfirmation(link, now);
    }
}

void LobbyPeer::listen(Way& way) {
    // clang-format off
    way.session->receive([this](const SignalledSession::Event& event) {
        if (event.kind == SignalledSession::EventKind::Failed) {
            core::Log::info("A player of the lobby stays connected through the lobby server, since its direct connection did not open: {}", event.message);
            return;
        }

        // A connection that opens needs the server, and without it the signals reach nobody.
        if (place == nullptr || place->isLost()) {
            return;
        }

        LobbyProtocol::write(connection->writer, {.kind = LobbyProtocol::Kind::Signal, .place = placeNumber, .station = event.player, .text = std::string(event.text)});
        connection->sendWritten();
    });
    way.peer->receive([this, &way](const Peer::Event& event) {
        hearSession(way, event);
    });
    // clang-format on
}

// The direct connection measures its own round trip.
void LobbyPeer::measure(Link& link, double now) {
    if (link.sendsDirectly || link.settling || now - link.pingedAt < kPingInterval) {
        return;
    }

    link.pingedAt = now;
    core::ByteWriter time;
    time.writeDouble(now);
    relay(link, Kind::Ping, Peer::Channel::Unreliable, 0, time.getBytes());
}

// Only what went directly waits for a confirmation, since the server loses nothing. A connection that has no room for it yet takes it later.
void LobbyPeer::sendConfirmation(Link& link, double now) {
    const bool news = link.ordered.arrived != link.ordered.confirmed || link.unordered.arrived != link.unordered.confirmed;
    if (!news || now - link.confirmedAt < kConfirmationInterval || !reachesDirectly(link)) {
        return;
    }

    link.confirmedAt = now;
    core::ByteWriter counts;
    counts.writeVarint(link.ordered.arrived);
    counts.writeVarint(link.unordered.arrived);
    try {
        sendDirectly(link, Kind::Confirmation, Peer::Channel::ReliableUnordered, 0, counts.getBytes());
    } catch (const core::ContractError& error) {
        if (!Failure::hasCode(error, Failure::Code::Busy)) {
            throw;
        }

        return;
    }

    link.ordered.confirmed = link.ordered.arrived;
    link.unordered.confirmed = link.unordered.arrived;
}

// The session names the players by their stations. A direct connection that opens after its player left or fell back is of no use.
void LobbyPeer::hearSession(const Way& way, const Peer::Event& event) {
    const auto found = findStation(event.player);
    if (found == links.end() || found->second.fellBack) {
        if (event.kind == Peer::EventKind::Joined && way.session->reaches(event.player)) {
            way.peer->disconnect(event.player);
        }

        return;
    }

    auto& [other, link] = *found;
    switch (event.kind) {
    case Peer::EventKind::Joined:
        link.sendsDirectly = true;
        return;
    case Peer::EventKind::Left:
        fallBack(other, link);
        return;
    case Peer::EventKind::Received:
        if (!read(other, link, event.channel, event.data)) {
            disconnect(other);
        }

        return;
    }
}

// A connection that the server opened again waits for the answer of the other side first.
void LobbyPeer::fallBack(std::uint32_t other, Link& link) {
    if (link.away) {
        endLink(other, place != nullptr);
        return;
    }

    link.sendsDirectly = false;
    link.fellBack = true;
    if (reachesDirectly(link)) {
        link.way->peer->disconnect(link.station);
    }

    if (!link.settling) {
        relayKept(link);
    }
}

// The other side may not have noticed yet that the connection ended, so it hears it through the server.
void LobbyPeer::relayKept(Link& link) {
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

// A client whose lobby ended before its server joined hears it leave too.
void LobbyPeer::end() {
    place = nullptr;
    openings.clear();
    endAwaited([](std::uint32_t, std::uint32_t) { return true; });
    while (!links.empty()) {
        const std::uint32_t left = links.begin()->first;
        links.erase(links.begin());
        addLeave(left, false);
    }

    if (role == Peer::Role::Client && !reached) {
        addLeave(kNoPlayer, false);
    }

    for (Way& way : ways) {
        way.peer.reset();
        way.session.reset();
    }
}

void LobbyPeer::addLeave(std::uint32_t other, bool mayReturn) {
    ++unreadLeaves[other];
    events.addLeave(other, mayReturn);
}

void LobbyPeer::writeMark(Kind kind, std::uint64_t number) {
    header.writeVarint((number << kKindBits) | static_cast<std::uint64_t>(kind));
}

void LobbyPeer::relay(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data) {
    header.clear();
    header.writeVarint(link.epoch);
    writeMark(kind, number);
    connection->relay(placeNumber, link.station, channel, header.getBytes(), data);
}

void LobbyPeer::sendDirectly(const Link& link, Kind kind, Peer::Channel channel, std::uint64_t number, std::span<const std::byte> data) {
    header.clear();
    writeMark(kind, number);
    header.writeBytes(data);
    link.way->peer->send(link.station, channel, header.getBytes());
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
