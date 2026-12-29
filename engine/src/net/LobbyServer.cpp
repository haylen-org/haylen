#include "haylen/net/LobbyServer.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <functional>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Crypto.hpp"
#include "haylen/core/Hex.hpp"
#include "net/HostLimits.hpp"
#include "net/LobbyProtocol.hpp"
#include "net/LobbyRefusal.hpp"
#include "net/RateLimit.hpp"

namespace haylen::net {

std::shared_ptr<LobbyServer> LobbyServer::create(const Options& options) {
    if (options.maxLobbies == 0 || options.maxMembers == 0 || options.maxLobbiesPerPlayer == 0) {
        throw std::invalid_argument("The options \"maxLobbies\", \"maxMembers\" and \"maxLobbiesPerPlayer\" of a lobby server are above 0.");
    }

    if (!std::isfinite(options.maxRequestsPerSecond) || options.maxRequestsPerSecond < kSearchCost) {
        throw std::invalid_argument(std::format("The option \"maxRequestsPerSecond\" of a lobby server is a number of {} or more.", kSearchCost));
    }

    if (!std::isfinite(options.maxBytesPerSecond) || options.maxBytesPerSecond < kMinBytesPerSecond) {
        throw std::invalid_argument(std::format("The option \"maxBytesPerSecond\" of a lobby server is a number of {} or more.", kMinBytesPerSecond));
    }

    const bool bounded = std::isfinite(options.maxFailedJoinsPerMinute) && std::isfinite(options.maxAddressFailedJoinsPerMinute);
    if (!bounded || options.maxFailedJoinsPerMinute < 1.0 || options.maxAddressFailedJoinsPerMinute < 1.0) {
        throw std::invalid_argument("The options \"maxFailedJoinsPerMinute\" and \"maxAddressFailedJoinsPerMinute\" of a lobby server are numbers of 1 or more.");
    }

    if (!std::isfinite(options.greetingTimeout) || options.greetingTimeout <= 0.0) {
        throw std::invalid_argument("The option \"greetingTimeout\" of a lobby server is a number of seconds above 0.");
    }

    if (!std::isfinite(options.resumeWindow) || options.resumeWindow < 0.0) {
        throw std::invalid_argument("The option \"resumeWindow\" of a lobby server is a number of seconds of 0 or more.");
    }

    return std::shared_ptr<LobbyServer>(new LobbyServer(options));
}

LobbyServer::LobbyServer(const Options& value) : options(value), addressFailedJoins(std::make_unique<HostLimits>(value.maxAddressFailedJoinsPerMinute / kSecondsPerMinute, value.maxAddressFailedJoinsPerMinute)) {}

LobbyServer::~LobbyServer() = default;

void LobbyServer::addPeer(Peer peer) {
    if (closed) {
        throw std::logic_error("The lobby server is closed, so it serves no other peer.");
    }

    if (peer.getRole() != Peer::Role::Server) {
        throw std::invalid_argument("A lobby server serves its lobbies on the peer of a server, such as the one of \"net.newWebSocketServer\".");
    }

    const std::uint64_t largest = peer.getMaxMessageSize(Peer::Channel::ReliableOrdered);
    if (largest < LobbyProtocol::kMaxAnswerSize) {
        throw std::invalid_argument(std::format("A lobby server needs a peer with a \"maxMessageSize\" of {} or more, which the answer of a search takes at most, and this one has {}.", LobbyProtocol::kMaxAnswerSize, largest));
    }

    // A message that one peer carries and another one refuses would end the player that it goes to.
    const std::uint64_t shared = peers.empty() ? largest : peers.front().getMaxMessageSize(Peer::Channel::ReliableOrdered);
    if (largest != shared) {
        throw std::invalid_argument(std::format("The peers of one lobby server need the same \"maxMessageSize\", and this one has {} while the others have {}.", largest, shared));
    }

    peers.push_back(std::move(peer));
}

bool LobbyServer::update(double time) {
    now = time;
    bool heard = false;
    for (std::size_t index = 0; index < peers.size(); ++index) {
        // clang-format off
        peers[index].receive([this, index, &heard](const Peer::Event& event) {
            hear({index, event.player}, event);
            heard = true;
        });
        // clang-format on
    }

    for (const ClientKey& key : std::exchange(replaced, {})) {
        disconnect(key);
    }

    endOverdue();
    removeEnded();
    return heard;
}

LobbyServer::Stats LobbyServer::getStats() const noexcept {
    Stats stats{.players = static_cast<std::uint32_t>(connections.size()), .lobbies = static_cast<std::uint32_t>(lobbies.size()), .members = 0, .relayedBytes = relayedBytes};
    for (const auto& [id, lobby] : lobbies) {
        stats.members += static_cast<std::uint32_t>(lobby->members.size());
    }

    return stats;
}

void LobbyServer::close() noexcept {
    closed = true;
    connections.clear();
    replaced.clear();
    codes.clear();
    lobbies.clear();
    clients.clear();
    peers.clear();
}

// A player that breaks the protocol leaves the server, since nothing that it sends after that can be trusted.
void LobbyServer::hear(ClientKey key, const Peer::Event& event) {
    if (event.kind == Peer::EventKind::Joined) {
        const std::uint32_t number = nextClient++;
        Client& client = *clients.emplace(number, std::make_unique<Client>()).first->second;
        connections.insert_or_assign(key, &client);
        client.number = number;
        client.key = key;
        client.requests = std::make_unique<RateLimit>(options.maxRequestsPerSecond, now);
        client.bytes = std::make_unique<RateLimit>(RateLimit::withBurst(options.maxBytesPerSecond, options.maxBytesPerSecond * kBurstSeconds, now));
        client.failedJoins = std::make_unique<RateLimit>(RateLimit::withBurst(options.maxFailedJoinsPerMinute / kSecondsPerMinute, options.maxFailedJoinsPerMinute, now));
        client.address = event.address;
        client.deadline = now + options.greetingTimeout;
        return;
    }

    const auto found = connections.find(key);
    if (found == connections.end()) {
        return;
    }

    Client& client = *found->second;
    if (event.kind == Peer::EventKind::Left) {
        lose(client);
        return;
    }

    if (client.ended || client.lost || client.refused) {
        return;
    }

    try {
        if (LobbyProtocol::isRelay(event.data)) {
            relay(client, event.channel, event.data);
            return;
        }

        answer(client, event.data);
    } catch (const std::invalid_argument&) {
        client.ended = true;
    }
}

void LobbyServer::answer(Client& client, std::span<const std::byte> data) {
    LobbyProtocol::Message message = LobbyProtocol::read(data);
    const bool searches = message.kind == LobbyProtocol::Kind::Find || message.kind == LobbyProtocol::Kind::JoinOrHost;
    const double cost = searches ? kSearchCost : 1.0;
    if (!client.requests->hasRoom(now, cost)) {
        throw std::invalid_argument("The player asks more of the lobby server than it answers.");
    }

    client.requests->take(cost);
    if (client.greeted == (message.kind == LobbyProtocol::Kind::Hello)) {
        throw std::invalid_argument("A player greets the lobby server once, before anything else.");
    }

    switch (message.kind) {
    case LobbyProtocol::Kind::Hello:
        greet(client, message.count, std::move(message.text), findHeld(message.member, message.secret));
        return;
    case LobbyProtocol::Kind::Host:
        host(client, message.place, {.maxMembers = message.count, .visibility = message.visibility, .data = std::move(message.data), .memberData = std::move(message.memberData), .appVersion = std::move(message.version)});
        return;
    case LobbyProtocol::Kind::Join:
        join(client, message.place, message.text, {.memberData = std::move(message.memberData), .appVersion = std::move(message.version)});
        return;
    case LobbyProtocol::Kind::JoinOrHost:
        joinOrHost(client, message.place, message.filter, {.maxMembers = message.count, .visibility = message.visibility, .data = std::move(message.data), .memberData = std::move(message.memberData), .appVersion = std::move(message.version)});
        return;
    case LobbyProtocol::Kind::ReplaceData:
        replaceData(client, message.place, std::move(message.data), data.size());
        return;
    case LobbyProtocol::Kind::ReplaceMemberData:
        replaceMemberData(client, message.place, std::move(message.memberData), data.size());
        return;
    case LobbyProtocol::Kind::RemoveMember:
        removeMember(client, message.place, message.member);
        return;
    case LobbyProtocol::Kind::TransferOwnership:
        transferOwnership(client, message.place, message.member);
        return;
    case LobbyProtocol::Kind::SetLocked:
        setLocked(client, message.place, message.locked);
        return;
    case LobbyProtocol::Kind::Leave:
        leave(client, message.place);
        return;
    case LobbyProtocol::Kind::Find:
        find(client, message.place, message.filter, message.version);
        return;
    case LobbyProtocol::Kind::OpenPeer:
        openPeer(client, message.place, message.role, message.ways);
        return;
    case LobbyProtocol::Kind::ClosePeer:
        closePeer(client, message.place);
        return;
    case LobbyProtocol::Kind::Cut:
        cut(client, message.place, message.station);
        return;
    case LobbyProtocol::Kind::Signal:
        signal(client, message.place, message.station, std::move(message.text));
        return;
    default:
        throw std::invalid_argument("The player sent a message that only a lobby server sends.");
    }
}

// The player of another version closes the connection itself once it read why, since ending it here could lose the answer.
void LobbyServer::greet(Client& client, std::uint32_t version, std::string name, Client* held) {
    client.greeted = true;
    client.name = std::move(name);
    if (version != LobbyProtocol::kVersion) {
        client.refused = true;
        client.deadline = now + options.greetingTimeout;
        refuse(client, 0, LobbyRefusal::Version);
        return;
    }

    if (held != nullptr) {
        resume(*held, client);
        return;
    }

    client.secret = core::Hex::encode(core::Crypto::randomBytes(kSecretBytes));
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Greeted, .member = client.number, .window = getWindow(), .secret = client.secret});
    send(client, Peer::Channel::ReliableOrdered);
}

// The secret is worth nothing once the window ended, even before the player is gone, and the time of the comparison tells nothing of it.
LobbyServer::Client* LobbyServer::findHeld(std::uint32_t number, std::string_view secret) {
    const auto found = clients.find(number);
    if (found == clients.end()) {
        return nullptr;
    }

    Client& held = *found->second;
    const bool living = !held.secret.empty() && !held.ended && !held.places.empty() && (held.key || now < held.deadline);
    return living && core::Crypto::equals(core::Crypto::toBytes(held.secret), core::Crypto::toBytes(secret)) ? &held : nullptr;
}

// The player takes over the connection that greeted, and an earlier connection that it still seems to hold ends first. The answer to the greeting follows all the places, so a place that the server did not name before it is gone.
void LobbyServer::resume(Client& held, Client& fresh) {
    if (held.key) {
        replaced.push_back(*held.key);
        connections.erase(*held.key);
        leaveAway(held);
    }

    held.key = std::exchange(fresh.key, std::nullopt);
    held.address = fresh.address;
    held.lost = false;
    connections[*held.key] = &held;
    clients.erase(fresh.number);
    for (const auto& [place, lobby] : held.places) {
        const Member& member = getMember(*lobby, held);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Resumed, .place = place, .station = member.station.number});
        send(held, Peer::Channel::ReliableOrdered);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::OwnerChanged, .place = place, .member = lobby->owner});
        send(held, Peer::Channel::ReliableOrdered);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::DataChanged, .place = place, .data = lobby->data});
        send(held, Peer::Channel::ReliableOrdered);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::LockChanged, .place = place, .locked = lobby->locked});
        send(held, Peer::Channel::ReliableOrdered);
        tellMembers(*lobby, member);
        tellConnection(*lobby, member);
        introduce(*lobby, member, true);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Settled, .place = place});
        send(held, Peer::Channel::ReliableOrdered);
    }

    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Greeted, .member = held.number, .window = getWindow(), .again = true, .secret = held.secret});
    send(held, Peer::Channel::ReliableOrdered);
}

void LobbyServer::lose(Client& client) {
    client.lost = false;
    if (client.key) {
        connections.erase(*client.key);
        client.key.reset();
    }

    if (client.places.empty() || options.resumeWindow <= 0.0) {
        client.ended = true;
        return;
    }

    leaveAway(client);
}

void LobbyServer::leaveAway(Client& client) {
    client.key.reset();
    client.deadline = now + options.resumeWindow;
    for (const auto& [place, lobby] : client.places) {
        tellConnection(*lobby, getMember(*lobby, client));
    }
}

void LobbyServer::tellConnection(const Lobby& lobby, const Member& member) {
    for (const Member& other : lobby.members) {
        if (other.number != member.number) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::ConnectionChanged, .place = other.place, .member = member.number, .connected = member.client->key.has_value()});
            send(*other.client, Peer::Channel::ReliableOrdered);
        }
    }
}

void LobbyServer::tellMembers(const Lobby& lobby, const Member& member) {
    for (const Member& other : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Joined, .place = member.place, .member = other.number, .text = other.client->name, .memberData = other.data});
        send(*member.client, Peer::Channel::ReliableOrdered);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::ConnectionChanged, .place = member.place, .member = other.number, .connected = other.client->key.has_value()});
        send(*member.client, Peer::Channel::ReliableOrdered);
    }
}

void LobbyServer::host(Client& client, std::uint32_t place, Request request) {
    if (place == 0 || request.maxMembers == 0 || client.places.contains(place)) {
        throw std::invalid_argument("The player asks for a lobby that no player can host.");
    }

    if (client.places.size() >= options.maxLobbiesPerPlayer) {
        refuse(client, place, LobbyRefusal::TooManyLobbies);
        return;
    }

    if (request.maxMembers > options.maxMembers) {
        refuse(client, place, LobbyRefusal::TooManyMembers);
        return;
    }

    if (!makeRoom()) {
        refuse(client, place, LobbyRefusal::ServerFull);
        return;
    }

    auto made = std::make_unique<Lobby>(Lobby{.id = makeId(), .code = makeCode(), .maxMembers = request.maxMembers, .visibility = request.visibility, .data = std::move(request.data), .appVersion = std::move(request.appVersion)});
    Lobby& lobby = *made;
    codes.emplace(lobby.code, &lobby);
    lobbies.emplace(lobby.id, std::move(made));
    enter(client, place, lobby, std::move(request.memberData));
}

bool LobbyServer::makeRoom() {
    if (lobbies.size() < options.maxLobbies) {
        return true;
    }

    const Lobby* abandoned = nullptr;
    double earliest = std::numeric_limits<double>::infinity();
    for (const auto& [id, lobby] : lobbies) {
        double until = 0.0;
        for (const Member& member : lobby->members) {
            until = std::max(until, member.client->key ? std::numeric_limits<double>::infinity() : member.client->deadline);
        }

        if (until < earliest) {
            abandoned = lobby.get();
            earliest = until;
        }
    }

    if (abandoned == nullptr) {
        return false;
    }

    // The lobby ends with its last member.
    for (std::size_t left = abandoned->members.size(); left > 0; --left) {
        const Member& member = abandoned->members.front();
        leave(*member.client, member.place);
    }

    return true;
}

// The fullest lobby takes the player, so lobbies fill up one after the other. The choice and the place are one step, so nobody takes the last place in between.
void LobbyServer::joinOrHost(Client& client, std::uint32_t place, const core::Variant& filter, Request request) {
    Lobby* best = nullptr;
    for (const auto& [id, lobby] : lobbies) {
        const bool fuller = best == nullptr || lobby->members.size() > best->members.size();
        if (fuller && isFound(*lobby, filter, request.appVersion) && !findObstacle(client, *lobby, request.appVersion)) {
            best = lobby.get();
        }
    }

    if (best == nullptr) {
        host(client, place, std::move(request));
        return;
    }

    if (place == 0 || client.places.contains(place)) {
        throw std::invalid_argument("The player asks for a place that it holds already.");
    }

    enter(client, place, *best, std::move(request.memberData));
}

void LobbyServer::join(Client& client, std::uint32_t place, std::string_view name, Request request) {
    if (place == 0 || client.places.contains(place)) {
        throw std::invalid_argument("The player asks for a place that it holds already.");
    }

    // A refused player learns nothing of the name, not even whether it would have found a lobby.
    if (!canFailJoin(client)) {
        refuse(client, place, LobbyRefusal::TooManyFailedJoins);
        return;
    }

    Lobby* lobby = findLobby(name);
    if (lobby == nullptr) {
        countFailedJoin(client);
        refuse(client, place, LobbyRefusal::NotFound);
        return;
    }

    if (const std::optional<LobbyRefusal> obstacle = findObstacle(client, *lobby, request.appVersion)) {
        refuse(client, place, *obstacle, lobby->appVersion);
        return;
    }

    enter(client, place, *lobby, std::move(request.memberData));
}

// A player that cannot play with the members hears that first, since no later moment changes it.
std::optional<LobbyRefusal> LobbyServer::findObstacle(const Client& client, const Lobby& lobby, std::string_view appVersion) const {
    if (std::ranges::any_of(client.places, [&lobby](const auto& held) { return held.second == &lobby; })) {
        return LobbyRefusal::Entered;
    }

    if (lobby.appVersion != appVersion) {
        return LobbyRefusal::AppVersion;
    }

    if (lobby.locked) {
        return LobbyRefusal::Locked;
    }

    if (client.places.size() >= options.maxLobbiesPerPlayer) {
        return LobbyRefusal::TooManyLobbies;
    }

    return lobby.members.size() >= lobby.maxMembers ? std::optional(LobbyRefusal::Full) : std::nullopt;
}

bool LobbyServer::isFound(const Lobby& lobby, const core::Variant& filter, std::string_view appVersion) {
    const bool open = lobby.visibility == MatchmakerClient::Visibility::Public && !lobby.locked && lobby.appVersion == appVersion && lobby.members.size() < lobby.maxMembers;
    const bool attended = open && std::ranges::any_of(lobby.members, [](const Member& member) { return member.client->key.has_value(); });
    return attended && LobbyProtocol::matches(lobby.data, filter);
}

// A transport that knows no address of its players leaves the count of each player alone.
bool LobbyServer::canFailJoin(Client& client) {
    return client.failedJoins->hasRoom(now) && (client.address.empty() || addressFailedJoins->hasRoom(client.address, now));
}

void LobbyServer::countFailedJoin(Client& client) {
    client.failedJoins->take();
    if (!client.address.empty()) {
        addressFailedJoins->take(client.address, now);
    }
}

// The new member hears the lobby, its owner and every member, itself among them, and the others hear it join.
void LobbyServer::enter(Client& client, std::uint32_t place, Lobby& lobby, core::Variant memberData) {
    const std::uint32_t number = lobby.nextMember++;
    lobby.members.push_back({.number = number, .client = &client, .place = place, .station = {}, .data = std::move(memberData)});
    client.places.emplace(place, &lobby);
    if (lobby.members.size() == 1) {
        lobby.owner = number;
    }

    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Entered, .place = place, .member = number, .count = lobby.maxMembers, .locked = lobby.locked, .bytesPerSecond = getRate(), .text = lobby.id, .code = lobby.code, .data = lobby.data});
    send(client, Peer::Channel::ReliableOrdered);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::OwnerChanged, .place = place, .member = lobby.owner});
    send(client, Peer::Channel::ReliableOrdered);

    tellMembers(lobby, lobby.members.back());
    for (const Member& other : lobby.members) {
        if (other.number != number) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Joined, .place = other.place, .member = number, .text = client.name, .memberData = lobby.members.back().data});
            send(*other.client, Peer::Channel::ReliableOrdered);
        }
    }
}

// A place that the player left already is gone, such as one that the server ended while the player let it go.
void LobbyServer::leave(Client& client, std::uint32_t place) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Lobby& lobby = *held->second;
    client.places.erase(held);
    Member& member = getMember(lobby, client);
    const std::uint32_t number = member.number;
    closeStation(lobby, member);
    std::erase_if(lobby.members, [number](const Member& other) { return other.number == number; });
    if (!client.key && client.places.empty()) {
        client.ended = true;
    }

    if (lobby.members.empty()) {
        codes.erase(lobby.code);
        lobbies.erase(lobbies.find(lobby.id));
        return;
    }

    for (const Member& other : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Left, .place = other.place, .member = number});
        send(*other.client, Peer::Channel::ReliableOrdered);
    }

    // The next owner is the member that joined first, and one that is away only when nobody else is left.
    if (lobby.owner == number) {
        const auto present = std::ranges::find_if(lobby.members, [](const Member& other) { return other.client->key.has_value(); });
        lobby.owner = present != lobby.members.end() ? present->number : lobby.members.front().number;
        tellOwner(lobby);
    }
}

void LobbyServer::tellOwner(const Lobby& lobby) {
    for (const Member& member : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::OwnerChanged, .place = member.place, .member = lobby.owner});
        send(*member.client, Peer::Channel::ReliableOrdered);
    }
}

LobbyServer::Lobby* LobbyServer::findOwned(const Client& client, std::uint32_t place) {
    const auto held = client.places.find(place);
    const bool owned = held != client.places.end() && getMember(*held->second, client).number == held->second->owner;
    return owned ? held->second : nullptr;
}

bool LobbyServer::payForData(Client& client, std::uint32_t place, std::size_t size) {
    const double cost = std::min(static_cast<double>(size * client.places.at(place)->members.size()), options.maxBytesPerSecond);
    if (!client.bytes->hasRoom(now, cost)) {
        refuse(client, place, LobbyRefusal::TooMuchTraffic);
        leave(client, place);
        return false;
    }

    client.bytes->take(cost);
    return true;
}

void LobbyServer::replaceData(Client& client, std::uint32_t place, core::Variant data, std::size_t size) {
    Lobby* const lobby = findOwned(client, place);
    if (lobby == nullptr || !payForData(client, place, size)) {
        return;
    }

    lobby->data = std::move(data);
    for (const Member& member : lobby->members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::DataChanged, .place = member.place, .data = lobby->data});
        send(*member.client, Peer::Channel::ReliableOrdered);
    }
}

void LobbyServer::replaceMemberData(Client& client, std::uint32_t place, core::Variant data, std::size_t size) {
    const auto held = client.places.find(place);
    if (held == client.places.end() || !payForData(client, place, size)) {
        return;
    }

    Lobby& lobby = *held->second;
    Member& changed = getMember(lobby, client);
    changed.data = std::move(data);
    for (const Member& member : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::MemberDataChanged, .place = member.place, .member = changed.number, .memberData = changed.data});
        send(*member.client, Peer::Channel::ReliableOrdered);
    }
}

// The member hears why it left before its place is gone.
void LobbyServer::removeMember(const Client& client, std::uint32_t place, std::uint32_t number) {
    Lobby* const lobby = findOwned(client, place);
    if (lobby == nullptr || number == lobby->owner) {
        return;
    }

    const auto found = std::ranges::find(lobby->members, number, &Member::number);
    if (found == lobby->members.end()) {
        return;
    }

    Client& removed = *found->client;
    const std::uint32_t left = found->place;
    refuse(removed, left, LobbyRefusal::Removed);
    leave(removed, left);
}

void LobbyServer::transferOwnership(const Client& client, std::uint32_t place, std::uint32_t number) {
    Lobby* const lobby = findOwned(client, place);
    if (lobby == nullptr || number == lobby->owner || std::ranges::find(lobby->members, number, &Member::number) == lobby->members.end()) {
        return;
    }

    // The peer of the earlier owner ends first, so no member ever hears two servers.
    Member& earlier = getMember(*lobby, client);
    if (earlier.station.role == Peer::Role::Server) {
        closeStation(*lobby, earlier);
    }

    lobby->owner = number;
    tellOwner(*lobby);
}

void LobbyServer::setLocked(const Client& client, std::uint32_t place, bool locked) {
    Lobby* const lobby = findOwned(client, place);
    if (lobby == nullptr || lobby->locked == locked) {
        return;
    }

    lobby->locked = locked;
    for (const Member& member : lobby->members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::LockChanged, .place = member.place, .locked = locked});
        send(*member.client, Peer::Channel::ReliableOrdered);
    }
}

void LobbyServer::find(Client& client, std::uint32_t request, const core::Variant& filter, std::string_view appVersion) {
    LobbyProtocol::Message answer{.kind = LobbyProtocol::Kind::Found, .place = request};
    for (const auto& [id, lobby] : lobbies) {
        if (!isFound(*lobby, filter, appVersion)) {
            continue;
        }

        answer.found.push_back({.lobby = id, .members = static_cast<std::uint32_t>(lobby->members.size()), .maxMembers = lobby->maxMembers, .data = lobby->data});
        if (answer.found.size() == LobbyProtocol::kMaxFound) {
            break;
        }
    }

    LobbyProtocol::write(writer, answer);
    send(client, Peer::Channel::ReliableOrdered);
}

// The player hears its own station first and then the ones that it reaches, which hear it in turn.
void LobbyServer::openPeer(Client& client, std::uint32_t place, Peer::Role role, std::uint32_t ways) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Lobby& lobby = *held->second;
    Member& member = getMember(lobby, client);
    if (member.station.number != 0) {
        throw std::invalid_argument("The player opens a second peer in a lobby.");
    }

    // The player handed the lobby over before it asked, and its app hears so in a moment.
    if (role == Peer::Role::Server && member.number != lobby.owner) {
        return;
    }

    member.station = {.number = lobby.nextStation++, .role = role, .ways = ways, .cut = {}};
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerOpened, .place = place, .member = member.number, .station = member.station.number, .ways = ways, .role = role});
    send(client, Peer::Channel::ReliableOrdered);
    introduce(lobby, member, false);
}

// A peer whose player is away hears of the others once the player came back, and the others of it.
void LobbyServer::introduce(Lobby& lobby, const Member& member, bool again) {
    for (const Member& other : lobby.members) {
        if (!other.client->key || !reaches(member.station, other.station)) {
            continue;
        }

        const std::uint32_t epoch = lobby.nextEpoch++;
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerOpened, .place = member.place, .member = other.number, .station = other.station.number, .ways = other.station.ways, .epoch = epoch, .again = again, .role = other.station.role});
        send(*member.client, Peer::Channel::ReliableOrdered);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerOpened, .place = other.place, .member = member.number, .station = member.station.number, .ways = member.station.ways, .epoch = epoch, .again = again, .role = member.station.role});
        send(*other.client, Peer::Channel::ReliableOrdered);
    }
}

void LobbyServer::closePeer(const Client& client, std::uint32_t place) {
    const auto held = client.places.find(place);
    if (held != client.places.end()) {
        closeStation(*held->second, getMember(*held->second, client));
    }
}

void LobbyServer::closeStation(Lobby& lobby, Member& member) {
    for (const Member& other : lobby.members) {
        if (!reaches(member.station, other.station)) {
            continue;
        }

        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerClosed, .place = other.place, .station = member.station.number});
        send(*other.client, Peer::Channel::ReliableOrdered);
    }

    member.station = {};
}

// The other side may have closed its peer or ended the connection meanwhile, which leaves nothing to end.
void LobbyServer::cut(const Client& client, std::uint32_t place, std::uint32_t station) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Member& member = getMember(*held->second, client);
    Member* other = findStation(*held->second, station);
    if (other == nullptr || !reaches(member.station, other->station)) {
        return;
    }

    member.station.cut.push_back(station);
    other->station.cut.push_back(member.station.number);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerClosed, .place = other->place, .station = member.station.number});
    send(*other->client, Peer::Channel::ReliableOrdered);
}

// A signal that is lost leaves the two players on the way through the server.
void LobbyServer::signal(Client& client, std::uint32_t place, std::uint32_t station, std::string text) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    const Member& member = getMember(*held->second, client);
    const Member* other = findStation(*held->second, station);
    if (other == nullptr || !reaches(member.station, other->station) || !client.bytes->hasRoom(now, static_cast<double>(text.size()))) {
        return;
    }

    client.bytes->take(static_cast<double>(text.size()));
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Signal, .place = other->place, .station = member.station.number, .text = std::move(text)});
    send(*other->client, Peer::Channel::ReliableOrdered);
}

// The other side may have closed its peer while the message was on its way, which then belongs to nobody. A player that sends too much loses the messages that the network may lose, and its place once it is a reliable one, since the order of what follows would break.
void LobbyServer::relay(Client& client, Peer::Channel channel, std::span<const std::byte> data) {
    const LobbyProtocol::RelayedMessage message = LobbyProtocol::readRelay(data);
    const auto held = client.places.find(message.place);
    if (held == client.places.end()) {
        return;
    }

    const auto cost = static_cast<double>(data.size());
    if (!client.bytes->hasRoom(now, cost)) {
        if (channel != Peer::Channel::Unreliable) {
            refuse(client, message.place, LobbyRefusal::TooMuchTraffic);
            leave(client, message.place);
        }

        return;
    }

    client.bytes->take(cost);
    const Member& member = getMember(*held->second, client);
    const Member* other = findStation(*held->second, message.station);
    if (other == nullptr || !other->client->key || !reaches(member.station, other->station)) {
        return;
    }

    LobbyProtocol::writeRelay(writer, other->place, member.station.number, {}, message.data);
    if (writer.size() > peers[other->client->key->first].getMaxMessageSize(channel)) {
        if (channel == Peer::Channel::Unreliable) {
            return;
        }

        throw std::invalid_argument("The player sent a message without room for the headers of the lobby server.");
    }

    send(*other->client, channel);
    relayedBytes += message.data.size();
}

void LobbyServer::refuse(Client& client, std::uint32_t place, LobbyRefusal refusal, std::string_view version) {
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Refused, .place = place, .refusal = refusal, .version = std::string(version)});
    send(client, Peer::Channel::ReliableOrdered);
}

// The connection of a player may have ended before the server read that it left, and then the peer takes nothing for it.
void LobbyServer::send(Client& client, Peer::Channel channel) {
    if (!client.key || client.ended || client.lost) {
        return;
    }

    try {
        peers[client.key->first].send(client.key->second, channel, writer.getBytes());
    } catch (const core::ContractError&) {
        client.lost = true;
    }
}

std::uint32_t LobbyServer::getWindow() const noexcept {
    return static_cast<std::uint32_t>(std::min(options.resumeWindow * kMillisecondsPerSecond, static_cast<double>(std::numeric_limits<std::uint32_t>::max())));
}

// The players keep to the rate by themselves, so the message that enters one tells it.
std::uint32_t LobbyServer::getRate() const noexcept {
    return static_cast<std::uint32_t>(std::min(options.maxBytesPerSecond, static_cast<double>(std::numeric_limits<std::uint32_t>::max())));
}

void LobbyServer::endOverdue() noexcept {
    for (const auto& [number, client] : clients) {
        const bool waits = !client->greeted || client->refused || !client->key;
        client->ended = client->ended || (waits && now >= client->deadline);
    }
}

// A player that leaves or goes away tells the members of its lobbies, whose connections may turn out to have ended too, so the walk repeats until none did.
void LobbyServer::removeEnded() {
    while (true) {
        const auto found = std::ranges::find_if(clients, [](const auto& entry) { return entry.second->ended || entry.second->lost; });
        if (found == clients.end()) {
            return;
        }

        Client& client = *found->second;
        const std::optional<ClientKey> key = client.key;
        if (client.ended) {
            while (!client.places.empty()) {
                leave(client, client.places.begin()->first);
            }

            if (key) {
                connections.erase(*key);
            }

            clients.erase(found);
        } else {
            lose(client);
        }

        if (key) {
            disconnect(*key);
        }
    }
}

// The connection of a player may have ended before the server read that it left, and then nothing is left to end.
void LobbyServer::disconnect(ClientKey key) const {
    try {
        peers[key.first].disconnect(key.second);
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }
    }
}

bool LobbyServer::reaches(const Station& from, const Station& to) noexcept {
    if (from.number == 0 || to.number == 0 || from.number == to.number || std::ranges::find(from.cut, to.number) != from.cut.end()) {
        return false;
    }

    const bool members = from.role == Peer::Role::Member && to.role == Peer::Role::Member;
    const bool served = (from.role == Peer::Role::Server && to.role == Peer::Role::Client) || (from.role == Peer::Role::Client && to.role == Peer::Role::Server);
    return members || served;
}

LobbyServer::Member& LobbyServer::getMember(Lobby& lobby, const Client& client) {
    return *std::ranges::find_if(lobby.members, [&client](const Member& member) { return member.client == &client; });
}

LobbyServer::Member* LobbyServer::findStation(Lobby& lobby, std::uint32_t station) noexcept {
    const auto found = std::ranges::find_if(lobby.members, [station](const Member& member) { return station != 0 && member.station.number == station; });
    return found == lobby.members.end() ? nullptr : &*found;
}

// A person types a code in any case, with spaces or dashes between its letters.
LobbyServer::Lobby* LobbyServer::findLobby(std::string_view name) noexcept {
    if (const auto found = lobbies.find(name); found != lobbies.end()) {
        return found->second.get();
    }

    std::string code;
    for (const char letter : name) {
        if (letter != ' ' && letter != '-') {
            code.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(letter))));
        }
    }

    const auto found = codes.find(code);
    return found == codes.end() ? nullptr : found->second;
}

std::string LobbyServer::makeId() const {
    std::string id;
    do {
        id = core::Hex::encode(core::Crypto::randomBytes(kIdBytes));
    } while (lobbies.contains(id));

    return id;
}

std::string LobbyServer::makeCode() const {
    std::string code;
    do {
        code.clear();
        for (const std::uint8_t byte : core::Crypto::randomBytes(kCodeSize)) {
            code.push_back(kCodeLetters[byte % kCodeLetters.size()]);
        }
    } while (codes.contains(code));

    return code;
}

} // namespace haylen::net
