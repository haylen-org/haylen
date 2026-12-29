#include "haylen/net/LobbyServer.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <functional>
#include <limits>
#include <stdexcept>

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

    endOverdue();
    removeEnded();
    return heard;
}

LobbyServer::Stats LobbyServer::getStats() const noexcept {
    Stats stats{.players = static_cast<std::uint32_t>(clients.size()), .lobbies = static_cast<std::uint32_t>(lobbies.size()), .members = 0, .relayedBytes = relayedBytes};
    for (const auto& [id, lobby] : lobbies) {
        stats.members += static_cast<std::uint32_t>(lobby->members.size());
    }

    return stats;
}

void LobbyServer::close() noexcept {
    closed = true;
    clients.clear();
    codes.clear();
    lobbies.clear();
    peers.clear();
}

// A player that breaks the protocol leaves the server, since nothing that it sends after that can be trusted.
void LobbyServer::hear(ClientKey key, const Peer::Event& event) {
    if (event.kind == Peer::EventKind::Joined) {
        Client& client = clients[key];
        client.requests = std::make_unique<RateLimit>(options.maxRequestsPerSecond, now);
        client.bytes = std::make_unique<RateLimit>(RateLimit::withBurst(options.maxBytesPerSecond, options.maxBytesPerSecond * kBurstSeconds, now));
        client.failedJoins = std::make_unique<RateLimit>(RateLimit::withBurst(options.maxFailedJoinsPerMinute / kSecondsPerMinute, options.maxFailedJoinsPerMinute, now));
        client.address = event.address;
        client.deadline = now + options.greetingTimeout;
        return;
    }

    const auto found = clients.find(key);
    if (found == clients.end()) {
        return;
    }

    Client& client = found->second;
    if (event.kind == Peer::EventKind::Left) {
        client.ended = true;
        client.left = true;
        return;
    }

    if (client.ended || client.refused) {
        return;
    }

    try {
        if (LobbyProtocol::isRelay(event.data)) {
            relay(key, client, event.channel, event.data);
            return;
        }

        answer(key, client, event.data);
    } catch (const std::invalid_argument&) {
        client.ended = true;
    }
}

void LobbyServer::answer(ClientKey key, Client& client, std::span<const std::byte> data) {
    LobbyProtocol::Message message = LobbyProtocol::read(data);
    const double cost = message.kind == LobbyProtocol::Kind::Find ? kSearchCost : 1.0;
    if (!client.requests->hasRoom(now, cost)) {
        throw std::invalid_argument("The player asks more of the lobby server than it answers.");
    }

    client.requests->take(cost);
    if (client.greeted == (message.kind == LobbyProtocol::Kind::Hello)) {
        throw std::invalid_argument("A player greets the lobby server once, before anything else.");
    }

    switch (message.kind) {
    case LobbyProtocol::Kind::Hello:
        greet(key, client, message.count, std::move(message.text));
        return;
    case LobbyProtocol::Kind::Host:
        host(key, client, message.place, message.count, message.visibility, std::move(message.data));
        return;
    case LobbyProtocol::Kind::Join:
        join(key, client, message.place, message.text);
        return;
    case LobbyProtocol::Kind::ReplaceData:
        replaceData(key, client, message.place, std::move(message.data), data.size());
        return;
    case LobbyProtocol::Kind::Leave:
        leave(key, client, message.place);
        return;
    case LobbyProtocol::Kind::Find:
        find(key, message.place, message.data);
        return;
    case LobbyProtocol::Kind::OpenPeer:
        openPeer(key, client, message.place, message.role, message.ways);
        return;
    case LobbyProtocol::Kind::ClosePeer:
        closePeer(key, client, message.place);
        return;
    case LobbyProtocol::Kind::Cut:
        cut(key, client, message.place, message.station);
        return;
    case LobbyProtocol::Kind::Signal:
        signal(key, client, message.place, message.station, std::move(message.text));
        return;
    default:
        throw std::invalid_argument("The player sent a message that only a lobby server sends.");
    }
}

// The player of another version closes the connection itself once it read why, since ending it here could lose the answer.
void LobbyServer::greet(ClientKey key, Client& client, std::uint32_t version, std::string name) {
    client.greeted = true;
    client.name = std::move(name);
    if (version != LobbyProtocol::kVersion) {
        client.refused = true;
        client.deadline = now + options.greetingTimeout;
        refuse(key, 0, LobbyRefusal::Version);
    }
}

void LobbyServer::host(ClientKey key, Client& client, std::uint32_t place, std::uint32_t maxMembers, MatchmakerClient::Visibility visibility, core::Variant data) {
    if (place == 0 || maxMembers == 0 || client.places.contains(place)) {
        throw std::invalid_argument("The player asks for a lobby that no player can host.");
    }

    if (client.places.size() >= options.maxLobbiesPerPlayer) {
        refuse(key, place, LobbyRefusal::TooManyLobbies);
        return;
    }

    if (maxMembers > options.maxMembers) {
        refuse(key, place, LobbyRefusal::TooManyMembers);
        return;
    }

    if (lobbies.size() >= options.maxLobbies) {
        refuse(key, place, LobbyRefusal::ServerFull);
        return;
    }

    auto made = std::make_unique<Lobby>(Lobby{.id = makeId(), .code = makeCode(), .maxMembers = maxMembers, .visibility = visibility, .data = std::move(data)});
    Lobby& lobby = *made;
    codes.emplace(lobby.code, &lobby);
    lobbies.emplace(lobby.id, std::move(made));
    enter(key, client, place, lobby);
}

void LobbyServer::join(ClientKey key, Client& client, std::uint32_t place, std::string_view name) {
    if (place == 0 || client.places.contains(place)) {
        throw std::invalid_argument("The player asks for a place that it holds already.");
    }

    // A refused player learns nothing of the name, not even whether it would have found a lobby.
    if (!canFailJoin(client)) {
        refuse(key, place, LobbyRefusal::TooManyFailedJoins);
        return;
    }

    Lobby* lobby = findLobby(name);
    if (lobby == nullptr) {
        countFailedJoin(client);
        refuse(key, place, LobbyRefusal::NotFound);
        return;
    }

    if (std::ranges::any_of(client.places, [lobby](const auto& held) { return held.second == lobby; })) {
        refuse(key, place, LobbyRefusal::Entered);
        return;
    }

    if (client.places.size() >= options.maxLobbiesPerPlayer) {
        refuse(key, place, LobbyRefusal::TooManyLobbies);
        return;
    }

    if (lobby->members.size() >= lobby->maxMembers) {
        refuse(key, place, LobbyRefusal::Full);
        return;
    }

    enter(key, client, place, *lobby);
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
void LobbyServer::enter(ClientKey key, Client& client, std::uint32_t place, Lobby& lobby) {
    const std::uint32_t number = lobby.nextMember++;
    lobby.members.push_back({.number = number, .client = key, .place = place, .station = {}});
    client.places.emplace(place, &lobby);
    if (lobby.members.size() == 1) {
        lobby.owner = number;
    }

    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Entered, .place = place, .member = number, .count = lobby.maxMembers, .bytesPerSecond = getRate(), .text = lobby.id, .code = lobby.code, .data = lobby.data});
    send(key, Peer::Channel::ReliableOrdered);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::OwnerChanged, .place = place, .member = lobby.owner});
    send(key, Peer::Channel::ReliableOrdered);

    for (const Member& member : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Joined, .place = place, .member = member.number, .text = clients.at(member.client).name});
        send(key, Peer::Channel::ReliableOrdered);
        if (member.number != number) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Joined, .place = member.place, .member = number, .text = client.name});
            send(member.client, Peer::Channel::ReliableOrdered);
        }
    }
}

// A place that the player left already is gone, such as one that the server ended while the player let it go.
void LobbyServer::leave(ClientKey key, Client& client, std::uint32_t place) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Lobby& lobby = *held->second;
    client.places.erase(held);
    Member& member = getMember(lobby, key);
    const std::uint32_t number = member.number;
    closeStation(lobby, member);
    std::erase_if(lobby.members, [number](const Member& other) { return other.number == number; });
    if (lobby.members.empty()) {
        codes.erase(lobby.code);
        lobbies.erase(lobbies.find(lobby.id));
        return;
    }

    const bool owned = lobby.owner == number;
    if (owned) {
        lobby.owner = lobby.members.front().number;
    }

    for (const Member& other : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Left, .place = other.place, .member = number});
        send(other.client, Peer::Channel::ReliableOrdered);
        if (owned) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::OwnerChanged, .place = other.place, .member = lobby.owner});
            send(other.client, Peer::Channel::ReliableOrdered);
        }
    }
}

// The app of a player checks that it owns the lobby, and the lobby may change its owner only when the owner leaves it. Every member takes the data, so it costs its bytes for each one, up to all that the player may send in a second.
void LobbyServer::replaceData(ClientKey key, Client& client, std::uint32_t place, core::Variant data, std::size_t size) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Lobby& lobby = *held->second;
    if (getMember(lobby, key).number != lobby.owner) {
        throw std::invalid_argument("The player changes the data of a lobby that another member owns.");
    }

    const double cost = std::min(static_cast<double>(size * lobby.members.size()), options.maxBytesPerSecond);
    if (!client.bytes->hasRoom(now, cost)) {
        refuse(key, place, LobbyRefusal::TooMuchTraffic);
        leave(key, client, place);
        return;
    }

    client.bytes->take(cost);
    lobby.data = std::move(data);
    for (const Member& member : lobby.members) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::DataChanged, .place = member.place, .data = lobby.data});
        send(member.client, Peer::Channel::ReliableOrdered);
    }
}

void LobbyServer::find(ClientKey key, std::uint32_t request, const core::Variant& filter) {
    LobbyProtocol::Message answer{.kind = LobbyProtocol::Kind::Found, .place = request};
    for (const auto& [id, lobby] : lobbies) {
        const bool open = lobby->visibility == MatchmakerClient::Visibility::Public && lobby->members.size() < lobby->maxMembers;
        if (!open || !LobbyProtocol::matches(lobby->data, filter)) {
            continue;
        }

        answer.found.push_back({.lobby = id, .members = static_cast<std::uint32_t>(lobby->members.size()), .maxMembers = lobby->maxMembers, .data = lobby->data});
        if (answer.found.size() == LobbyProtocol::kMaxFound) {
            break;
        }
    }

    LobbyProtocol::write(writer, answer);
    send(key, Peer::Channel::ReliableOrdered);
}

// The player hears its own station first and then the ones that it reaches, which hear it in turn.
void LobbyServer::openPeer(ClientKey key, const Client& client, std::uint32_t place, Peer::Role role, std::uint32_t ways) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Lobby& lobby = *held->second;
    Member& member = getMember(lobby, key);
    if (member.station.number != 0 || (role == Peer::Role::Server && member.number != lobby.owner)) {
        throw std::invalid_argument("The player opens a peer that its place in the lobby cannot hold.");
    }

    member.station = {.number = lobby.nextStation++, .role = role, .ways = ways, .cut = {}};
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerOpened, .place = place, .member = member.number, .station = member.station.number, .ways = ways, .role = role});
    send(key, Peer::Channel::ReliableOrdered);
    for (const Member& other : lobby.members) {
        if (!reaches(member.station, other.station)) {
            continue;
        }

        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerOpened, .place = place, .member = other.number, .station = other.station.number, .ways = other.station.ways, .role = other.station.role});
        send(key, Peer::Channel::ReliableOrdered);
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerOpened, .place = other.place, .member = member.number, .station = member.station.number, .ways = ways, .role = role});
        send(other.client, Peer::Channel::ReliableOrdered);
    }
}

void LobbyServer::closePeer(ClientKey key, const Client& client, std::uint32_t place) {
    const auto held = client.places.find(place);
    if (held != client.places.end()) {
        closeStation(*held->second, getMember(*held->second, key));
    }
}

void LobbyServer::closeStation(Lobby& lobby, Member& member) {
    for (const Member& other : lobby.members) {
        if (!reaches(member.station, other.station)) {
            continue;
        }

        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerClosed, .place = other.place, .station = member.station.number});
        send(other.client, Peer::Channel::ReliableOrdered);
    }

    member.station = {};
}

// The other side may have closed its peer or ended the connection meanwhile, which leaves nothing to end.
void LobbyServer::cut(ClientKey key, const Client& client, std::uint32_t place, std::uint32_t station) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    Member& member = getMember(*held->second, key);
    Member* other = findStation(*held->second, station);
    if (other == nullptr || !reaches(member.station, other->station)) {
        return;
    }

    member.station.cut.push_back(station);
    other->station.cut.push_back(member.station.number);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::PeerClosed, .place = other->place, .station = member.station.number});
    send(other->client, Peer::Channel::ReliableOrdered);
}

// A signal that is lost leaves the two players on the way through the server.
void LobbyServer::signal(ClientKey key, Client& client, std::uint32_t place, std::uint32_t station, std::string text) {
    const auto held = client.places.find(place);
    if (held == client.places.end()) {
        return;
    }

    const Member& member = getMember(*held->second, key);
    const Member* other = findStation(*held->second, station);
    if (other == nullptr || !reaches(member.station, other->station) || !client.bytes->hasRoom(now, static_cast<double>(text.size()))) {
        return;
    }

    client.bytes->take(static_cast<double>(text.size()));
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Signal, .place = other->place, .station = member.station.number, .text = std::move(text)});
    send(other->client, Peer::Channel::ReliableOrdered);
}

// The other side may have closed its peer while the message was on its way, which then belongs to nobody. A player that sends too much loses the messages that the network may lose, and its place once it is a reliable one, since the order of what follows would break.
void LobbyServer::relay(ClientKey key, Client& client, Peer::Channel channel, std::span<const std::byte> data) {
    const LobbyProtocol::RelayedMessage message = LobbyProtocol::readRelay(data);
    const auto held = client.places.find(message.place);
    if (held == client.places.end()) {
        return;
    }

    const auto cost = static_cast<double>(data.size());
    if (!client.bytes->hasRoom(now, cost)) {
        if (channel != Peer::Channel::Unreliable) {
            refuse(key, message.place, LobbyRefusal::TooMuchTraffic);
            leave(key, client, message.place);
        }

        return;
    }

    client.bytes->take(cost);
    const Member& member = getMember(*held->second, key);
    const Member* other = findStation(*held->second, message.station);
    if (other == nullptr || !reaches(member.station, other->station)) {
        return;
    }

    LobbyProtocol::writeRelay(writer, other->place, member.station.number, {}, message.data);
    if (writer.size() > peers[other->client.first].getMaxMessageSize(channel)) {
        if (channel == Peer::Channel::Unreliable) {
            return;
        }

        throw std::invalid_argument("The player sent a message without room for the headers of the lobby server.");
    }

    send(other->client, channel);
    relayedBytes += message.data.size();
}

void LobbyServer::refuse(ClientKey key, std::uint32_t place, LobbyRefusal refusal) {
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Refused, .place = place, .refusal = refusal});
    send(key, Peer::Channel::ReliableOrdered);
}

// The connection of a player may have ended before the server read that it left, and then the peer takes nothing for it.
void LobbyServer::send(ClientKey key, Peer::Channel channel) {
    const auto client = clients.find(key);
    if (client == clients.end() || client->second.ended) {
        return;
    }

    try {
        peers[key.first].send(key.second, channel, writer.getBytes());
    } catch (const core::ContractError&) {
        client->second.ended = true;
    }
}

// The players keep to the rate by themselves, so the message that enters one tells it.
std::uint32_t LobbyServer::getRate() const noexcept {
    return static_cast<std::uint32_t>(std::min(options.maxBytesPerSecond, static_cast<double>(std::numeric_limits<std::uint32_t>::max())));
}

void LobbyServer::endOverdue() noexcept {
    for (auto& [key, client] : clients) {
        const bool waits = !client.greeted || client.refused;
        client.ended = client.ended || (waits && now >= client.deadline);
    }
}

// A player that leaves tells the members of its lobbies, whose connections may turn out to have ended too, so the walk repeats until none ended.
void LobbyServer::removeEnded() {
    while (true) {
        const auto found = std::ranges::find_if(clients, [](const auto& entry) { return entry.second.ended; });
        if (found == clients.end()) {
            return;
        }

        const ClientKey key = found->first;
        while (!found->second.places.empty()) {
            leave(key, found->second, found->second.places.begin()->first);
        }

        const bool connected = !found->second.left;
        clients.erase(found);
        if (connected) {
            disconnect(key);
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

LobbyServer::Member& LobbyServer::getMember(Lobby& lobby, ClientKey key) {
    return *std::ranges::find_if(lobby.members, [key](const Member& member) { return member.client == key; });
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
