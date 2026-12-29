#include "net/DirectExchange.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Hex.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Log.hpp"
#include "net/PeerBacklog.hpp"

namespace haylen::net {

void DirectExchange::setServers(std::vector<NetworkEndpoint> value) {
    value.resize(std::min(value.size(), kMaxServers));
    servers = std::move(value);
}

void DirectExchange::setLocalEndpoints(std::vector<NetworkEndpoint> value) {
    localEndpoints = std::move(value);
}

void DirectExchange::forgetAddresses() {
    finishAsking();
    outerEndpoints.clear();
    firstAnswerAt.reset();
    knownSince.reset();
    for (auto& [player, link] : links) {
        if (link.signalled && !link.connection) {
            link = makeLink(link.attempt + 1);
        }
    }
}

bool DirectExchange::reaches(std::uint32_t player) const noexcept {
    const auto found = links.find(player);
    return found != links.end() && found->second.connection != nullptr;
}

DirectExchange::Link DirectExchange::makeLink(std::uint32_t attempt) {
    Link link;
    link.attempt = attempt;
    link.secretKey = UdpHandshake::makeRandomKey();
    link.publicKey = UdpHandshake::getPublicKey(link.secretKey);
    return link;
}

void DirectExchange::connect(std::uint32_t player) {
    links.insert_or_assign(player, makeLink(1));
}

// The two sides may start at once, lose a connection at different moments or start again while an old signal is on its way. The higher attempt wins, a side that is behind starts again at it, and a side that is ahead tells its own once more, so both end in the same attempt with keys that nobody used before.
void DirectExchange::signal(std::uint32_t player, std::string_view text) {
    Signal received;
    try {
        received = readSignal(text);
    } catch (const std::invalid_argument& error) {
        giveUp(player, Failure::Code::BadData, std::format("The player {} sent a signal that breaks the form of a direct connection. {}", player, error.what()));
        return;
    }

    if (!links.contains(player)) {
        links.emplace(player, makeLink(received.attempt));
    }

    Link& link = links.at(player);
    if (received.attempt < link.attempt) {
        link.signalled = false;
        return;
    }

    const bool repeated = received.attempt == link.attempt && link.otherKey == received.key;
    if (repeated) {
        return;
    }

    if (received.attempt == link.attempt && link.otherKey) {
        restart(player, link.attempt + 1);
        return;
    }

    if (received.attempt > link.attempt) {
        restart(player, received.attempt);
    }

    if (!take(player, received)) {
        giveUp(player, Failure::Code::BadData, std::format("The player {} sent a key that agrees no secret, so its direct connection cannot be sealed.", player));
    }
}

DirectExchange::Signal DirectExchange::readSignal(std::string_view text) {
    static constexpr std::string_view kSubject = "signal of a direct connection";
    const core::Json root = core::JsonReader::parseSubject(text, kSubject);
    const core::JsonReader reader = core::JsonReader::fromSubject(root, std::string(kSubject));
    reader.requireObject();

    Signal signal;
    const core::JsonReader attempt = reader.at("attempt");
    signal.attempt = attempt.readWhole<std::uint32_t>();
    if (signal.attempt == 0 || signal.attempt > kMaxAttempts) {
        attempt.fail(std::format("a whole number from 1 to {}", kMaxAttempts));
    }

    signal.key = readKey(reader.at("key").readText());
    const core::JsonReader addresses = reader.at("addresses");
    addresses.requireList();
    if (addresses.size() > kMaxAddresses) {
        addresses.fail(std::format("a list of at most {} addresses", kMaxAddresses));
    }

    for (std::size_t index = 0; index < addresses.size(); ++index) {
        const core::JsonReader item = addresses.item(index);
        const std::optional<NetworkEndpoint> endpoint = NetworkEndpoint::parse(item.readText());
        if (!endpoint) {
            item.fail("an address and a port, such as \"203.0.113.7:4000\"");
        }

        addUnique(signal.endpoints, *endpoint);
    }

    return signal;
}

UdpHandshake::Key DirectExchange::readKey(std::string_view text) {
    UdpHandshake::Key key{};
    const std::optional<std::vector<std::uint8_t>> bytes = core::Hex::decode(text);
    if (!bytes || bytes->size() != key.size()) {
        throw std::invalid_argument(std::format("The key of the signal needs {} hexadecimal digits.", key.size() * 2));
    }

    std::ranges::copy(*bytes, key.begin());
    return key;
}

std::string DirectExchange::writeKey(const UdpHandshake::Key& key) {
    return core::Hex::encode(key);
}

void DirectExchange::addUnique(std::vector<NetworkEndpoint>& endpoints, const NetworkEndpoint& endpoint) {
    if (std::ranges::find(endpoints, endpoint) == endpoints.end()) {
        endpoints.push_back(endpoint);
    }
}

bool DirectExchange::isReachable(const NetworkEndpoint& endpoint) const noexcept {
    if (!endpoint.address.isHost()) {
        return false;
    }

    const bool insideNetwork = std::ranges::any_of(outerEndpoints, [](const NetworkEndpoint& outer) { return outer.address.isPrivate(); });
    return !endpoint.address.isPrivate() || options.localAddresses || insideNetwork;
}

// The lower ID takes the keys of a client and the other one the keys of a server, so each direction has its own.
bool DirectExchange::take(std::uint32_t player, const Signal& received) {
    Link& link = links.at(player);
    const std::optional<UdpHandshake::Key> shared = UdpHandshake::exchange(link.secretKey, received.key);
    if (!shared) {
        return false;
    }

    const bool lower = localPlayer < player;
    const UdpHandshake::Keys keys = UdpHandshake::deriveKeys(*shared, std::nullopt, lower ? link.publicKey : received.key, lower ? received.key : link.publicKey);
    link.otherKey = received.key;
    link.cipher = std::make_unique<UdpCipher>(lower ? keys.client : keys.server, lower ? keys.server : keys.client);
    link.id = core::ByteReader(std::as_bytes(std::span(keys.resume))).readInteger<std::uint64_t>();
    link.offered = received.endpoints;
    return true;
}

void DirectExchange::restart(std::uint32_t player, std::uint32_t attempt) {
    if (reaches(player)) {
        events.add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
    }

    links.insert_or_assign(player, makeLink(attempt));
}

// Asks every STUN server until it answers, once a connection needs the addresses and the ones known are too old. A router may give a socket another port for every server, which the probes of the other side then find out.
void DirectExchange::ask(double time, Output output) {
    const bool needed = std::ranges::any_of(links, [](const auto& entry) { return !entry.second.signalled; });
    if (!asking && (!needed || knowsAddresses(time))) {
        return;
    }

    if (!asking) {
        asking = true;
        askedSince = time;
        queries.clear();
        outerEndpoints.clear();
        firstAnswerAt.reset();
    }

    if (!servers) {
        if (time - askedSince >= kNameTime) {
            finishAsking();
            knownSince = time;
        }

        return;
    }

    if (queries.empty() && !servers->empty()) {
        askedSince = time;
        askedAt = time - kQueryInterval;
        for (const NetworkEndpoint& server : *servers) {
            queries.push_back({.server = server, .transaction = StunMessage::makeTransaction()});
        }
    }

    const bool answered = std::ranges::all_of(queries, [](const Query& query) { return query.answered; });
    const bool late = time - askedSince >= kAnswerTime || (firstAnswerAt && time - *firstAnswerAt >= kLateAnswerTime);
    if (answered || late) {
        finishAsking();
        knownSince = time;
        return;
    }

    if (time - askedAt < kQueryInterval) {
        return;
    }

    askedAt = time;
    for (const Query& query : queries) {
        if (!query.answered) {
            control.clear();
            StunMessage::writeRequest(control, query.transaction);
            output(query.server, control.getBytes());
        }
    }
}

void DirectExchange::finishAsking() noexcept {
    asking = false;
    queries.clear();
}

bool DirectExchange::knowsAddresses(double time) const noexcept {
    return !asking && knownSince && time - *knownSince < kAnswerLife;
}

bool DirectExchange::hearAnswer(std::span<const std::byte> packet, double time) {
    for (Query& query : queries) {
        const std::optional<NetworkEndpoint> outer = StunMessage::readAnswer(packet, query.transaction);
        if (!outer) {
            continue;
        }

        query.answered = true;
        firstAnswerAt = firstAnswerAt.value_or(time);
        if (outer->address.isHost() && outer->port != 0) {
            addUnique(outerEndpoints, *outer);
        }

        return true;
    }

    return false;
}

void DirectExchange::tell(std::uint32_t player, Link& link) {
    std::vector<NetworkEndpoint> endpoints = outerEndpoints;
    if (options.localAddresses) {
        for (const NetworkEndpoint& endpoint : localEndpoints) {
            addUnique(endpoints, endpoint);
        }
    }

    core::Json addresses = core::Json::array();
    for (const NetworkEndpoint& endpoint : std::span(endpoints).first(std::min(endpoints.size(), kMaxAddresses))) {
        addresses.push_back(endpoint.toText());
    }

    const core::Json signal{{"attempt", link.attempt}, {"key", writeKey(link.publicKey)}, {"addresses", std::move(addresses)}};
    notices.push_back({.kind = SignalledSession::EventKind::Signal, .player = player, .text = signal.dump()});
    link.signalled = true;
}

void DirectExchange::hear(const NetworkEndpoint& from, std::span<const std::byte> packet, double time) {
    if (hearAnswer(packet, time)) {
        return;
    }

    const std::optional<UdpProtocol::Sealed> header = UdpProtocol::readSealedHeader(packet);
    if (!header) {
        return;
    }

    const auto found = std::ranges::find_if(links, [&header](const auto& entry) { return entry.second.cipher != nullptr && entry.second.id == header->connection; });
    if (found == links.end() || !found->second.packets.hasRoom(time)) {
        return;
    }

    const std::optional<UdpCipher::Opened> opened = found->second.cipher->open(*header, packet);
    if (!opened) {
        return;
    }

    found->second.packets.take();
    switch (header->kind) {
    case UdpProtocol::Kind::Probe:
        hearProbe(found, from, opened->packet, time);
        return;
    case UdpProtocol::Kind::Data:
        hearData(found, from, *opened, time);
        return;
    default:
        break;
    }

    if (found->second.connection) {
        leave(found->first);
    } else {
        giveUp(found->first, Failure::Code::Failed, std::format("The player {} ended the connection before it opened here.", found->first));
    }
}

// A probe that names the number of a path of this side came over that path and back, so the path carries packets both ways. An address that the signal did not name, such as the port that a router picked for this player alone, joins the paths.
void DirectExchange::hearProbe(Links::iterator found, const NetworkEndpoint& from, std::span<const std::byte> packet, double time) {
    auto& [player, link] = *found;
    const std::optional<UdpProtocol::Probe> probed = UdpProtocol::readProbe(packet);
    if (!probed || link.connection) {
        return;
    }

    auto path = std::ranges::find(link.paths, from, &Path::endpoint);
    if (path == link.paths.end()) {
        if (link.paths.size() >= kMaxPaths) {
            return;
        }

        link.paths.push_back({.endpoint = from, .heard = 0, .probedAt = std::nullopt});
        path = link.paths.end() - 1;
    }

    // The first probe of a path is answered at once.
    if (path->heard == 0) {
        path->probedAt.reset();
    }

    path->heard = probed->path;
    const auto number = static_cast<std::uint8_t>(path - link.paths.begin() + 1);
    if (probed->heard == number && localPlayer < player) {
        open(player, link, from, time);
    }
}

// The connection follows the other player to the address of its newest message, such as a phone that moves from Wi-Fi to mobile data. A message that breaks the form ends it.
void DirectExchange::hearData(Links::iterator found, const NetworkEndpoint& from, const UdpCipher::Opened& opened, double time) {
    auto& [player, link] = *found;
    if (!link.connection) {
        if (localPlayer < player) {
            return;
        }

        open(player, link, from, time);
    }

    try {
        // clang-format off
        link.connection->read(opened.packet, time, [this, sender = player](Peer::Channel channel, std::span<const std::byte> data) {
            events.add(Peer::EventKind::Received, sender, channel, data);
        });
        // clang-format on
    } catch (const std::invalid_argument&) {
        leave(player);
        return;
    }

    if (opened.newest) {
        link.endpoint = from;
    }
}

// The first packet leaves at once, since it tells the other side which path to take.
void DirectExchange::open(std::uint32_t player, Link& link, const NetworkEndpoint& endpoint, double time) {
    link.connection = std::make_unique<UdpConnection>(link.id, options.maxMessageSize, time - UdpConnection::kKeepAlive);
    link.endpoint = endpoint;
    link.paths.clear();
    events.add(Peer::EventKind::Joined, player, Peer::Channel::ReliableOrdered, {});
}

// The addresses of this side are known by now, which tell whether both sides share a private network.
void DirectExchange::beginProbing(Link& link, double time) {
    link.probingAt = time;
    for (const NetworkEndpoint& endpoint : link.offered) {
        if (isReachable(endpoint) && std::ranges::find(link.paths, endpoint, &Path::endpoint) == link.paths.end()) {
            link.paths.push_back({.endpoint = endpoint, .heard = 0, .probedAt = std::nullopt});
        }
    }
}

void DirectExchange::probe(Link& link, double time, Output output) {
    for (std::size_t index = 0; index < link.paths.size(); ++index) {
        Path& path = link.paths[index];
        if (path.probedAt && time - *path.probedAt < kProbeInterval) {
            continue;
        }

        path.probedAt = time;
        control.clear();
        UdpProtocol::writeProbe(control, link.id, {.path = static_cast<std::uint8_t>(index + 1), .heard = path.heard});
        output(path.endpoint, link.cipher->seal(control.getBytes()));
    }
}

bool DirectExchange::expire(std::uint32_t player, Link& link, double time) {
    if (link.connection) {
        const bool silent = link.connection->getSilence(time) > options.timeout;
        if (silent) {
            leave(player);
        }

        return silent;
    }

    if (link.probingAt && time - *link.probingAt > kProbeTime) {
        giveUp(player, Failure::Code::Failed, std::format("No direct way to the player {} opened within {} seconds, since the networks between the two let no packet through. A server that both reach can carry their messages.", player, kProbeTime));
        return true;
    }

    if (!link.probingAt && time - *link.startedAt > options.signalTimeout) {
        giveUp(player, Failure::Code::Timeout, std::format("The player {} answered no signal of its direct connection within {} seconds.", player, options.signalTimeout));
        return true;
    }

    return false;
}

void DirectExchange::update(double time, Output output) {
    ask(time, output);
    for (auto entry = links.begin(); entry != links.end();) {
        const std::uint32_t player = entry->first;
        Link& link = entry->second;
        ++entry;
        if (!link.startedAt) {
            link.startedAt = time;
            link.packets = RateLimit(options.maxPacketsPerSecond, time);
        }

        if (expire(player, link, time)) {
            continue;
        }

        if (!link.signalled && knowsAddresses(time)) {
            tell(player, link);
        }

        const bool agreed = link.signalled && link.otherKey;
        if (agreed && !link.probingAt) {
            beginProbing(link, time);
        }

        if (link.connection) {
            write(link, time, output);
        } else if (agreed) {
            probe(link, time, output);
        }
    }
}

void DirectExchange::flush(double time, Output output) {
    for (auto entry = links.begin(); entry != links.end();) {
        const std::uint32_t player = entry->first;
        Link& link = entry->second;
        ++entry;
        if (link.overfull) {
            sendDisconnect(link, output);
            leave(player);
        } else if (link.connection) {
            write(link, time, output);
        }
    }
}

void DirectExchange::write(Link& link, double time, Output output) {
    link.backlog.flush(*link.connection);
    link.connection->write(time, [&link, &output](std::span<const std::byte> packet) { output(link.endpoint, link.cipher->seal(packet)); });
}

// A server keeps what a client is slow to take, and one that takes too little leaves at the next write.
void DirectExchange::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    static_cast<void>(getOpenLink(player));
    Link& link = links.at(player);
    if (!serving || channel == Peer::Channel::Unreliable) {
        link.connection->send(channel, data);
        return;
    }

    if (!link.overfull && !link.backlog.send(*link.connection, channel, data)) {
        PeerBacklog::report(player);
        link.overfull = true;
    }
}

Peer::Stats DirectExchange::getStats(std::uint32_t player) const {
    return getOpenLink(player).connection->getStats();
}

// The copies are one sealed packet, so the other side opens the first that arrives and drops the rest as copies.
void DirectExchange::sendDisconnect(Link& link, Output output) {
    control.clear();
    control.writeInteger(static_cast<std::uint8_t>(UdpProtocol::Kind::Disconnect));
    control.writeInteger(link.id);
    const std::span<const std::byte> sealed = link.cipher->seal(control.getBytes());
    for (int copy = 0; copy < kDisconnectCopies; ++copy) {
        output(link.endpoint, sealed);
    }
}

// The messages that wait leave once before the end, and nothing sends again what the network loses of them.
void DirectExchange::disconnect(std::uint32_t player, double time, Output output) {
    static_cast<void>(getOpenLink(player));
    write(links.at(player), time, output);
    sendDisconnect(links.at(player), output);
    leave(player);
}

void DirectExchange::close(double time, Output output) {
    for (auto& [player, link] : links) {
        if (link.connection) {
            write(link, time, output);
            sendDisconnect(link, output);
        }
    }

    links.clear();
    events.clear();
    notices.clear();
}

void DirectExchange::fail(Failure::Code code, const std::string& reason) {
    while (!links.empty()) {
        giveUp(links.begin()->first, code, reason);
    }
}

// A player that ends before its connection opened leaves nobody.
void DirectExchange::leave(std::uint32_t player) {
    if (reaches(player)) {
        events.add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
    }

    links.erase(player);
}

// The app hears of the end of a connection that opened as the player who leaves, and only the log says why.
void DirectExchange::giveUp(std::uint32_t player, Failure::Code code, std::string reason) {
    const bool opened = reaches(player);
    leave(player);
    if (opened) {
        core::Log::info("The connection to the player {} ended. {}", player, reason);
        return;
    }

    notices.push_back({.kind = SignalledSession::EventKind::Failed, .player = player, .code = code, .message = std::move(reason)});
}

const DirectExchange::Link& DirectExchange::getOpenLink(std::uint32_t player) const {
    const auto found = links.find(player);
    if (found == links.end() || !found->second.connection) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", localPlayer, player));
    }

    return found->second;
}

// Hands the visitor a copy of the notices, so those that it causes wait for the next reading.
void DirectExchange::readNotices(Notify visitor) {
    const std::vector<Notice> reading = std::exchange(notices, {});
    for (const Notice& notice : reading) {
        visitor({.kind = notice.kind, .player = notice.player, .code = notice.code, .message = notice.message, .text = notice.text});
    }
}

} // namespace haylen::net
