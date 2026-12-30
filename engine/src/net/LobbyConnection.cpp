#include "haylen/net/LobbyConnection.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/net/Failure.hpp"
#include "net/LobbyMatchmaker.hpp"
#include "net/LobbyOutbox.hpp"
#include "net/LobbyPeer.hpp"
#include "net/LobbyPlace.hpp"
#include "net/LobbyProtocol.hpp"
#include "net/LobbyTransport.hpp"

namespace haylen::net {

std::shared_ptr<LobbyConnection> LobbyConnection::create(Peer peer, const Options& options) {
    if (peer.getRole() != Peer::Role::Client) {
        throw std::invalid_argument("A player reaches a lobby server through the peer of a client, such as the one of a WebSocket.");
    }

    if (options.playerName.size() > LobbyProtocol::kMaxTextSize || !core::Utf8::isValid(options.playerName)) {
        throw std::invalid_argument(std::format("The name of a player in a lobby has up to {} bytes of UTF-8.", LobbyProtocol::kMaxTextSize));
    }

    if (std::ranges::any_of(options.iceServers, [](const WebRtcSession::IceServer& server) { return server.urls.empty(); })) {
        throw std::invalid_argument("Every ICE server of a lobby connection needs one address or more in \"urls\".");
    }

    if (!std::isfinite(options.connectTimeout) || options.connectTimeout <= 0.0) {
        throw std::invalid_argument("The option \"connectTimeout\" of a lobby connection is a number of seconds above 0.");
    }

    return std::shared_ptr<LobbyConnection>(new LobbyConnection(std::move(peer), options));
}

LobbyConnection::LobbyConnection(Peer value, const Options& settings) : options(settings), matchmaker(std::make_unique<LobbyMatchmaker>(*this)), transport(std::make_unique<LobbyTransport>(*this)), peer(std::move(value)), outbox(std::make_unique<LobbyOutbox>()) {}

LobbyConnection::~LobbyConnection() = default;

MatchmakerClient LobbyConnection::getMatchmaker() noexcept {
    return matchmaker->getClient();
}

TransportClient LobbyConnection::getTransport() noexcept {
    return transport->getClient();
}

bool LobbyConnection::update(double now) {
    if (isOver()) {
        return false;
    }

    const std::shared_ptr<LobbyConnection> held = shared_from_this();
    updating = true;
    time = now;
    bool heard = false;
    core::FailureList raised;
    // clang-format off
    raised.attempt([this, &heard] {
        if (!peer) {
            return;
        }

        peer->receive([this, &heard](const Peer::Event& event) {
            hear(event);
            heard = true;
        });
    });
    // clang-format on

    endWait();
    if (!ending) {
        for (std::size_t index = 0; index < lobbyPeers.size(); ++index) {
            raised.attempt([this, index, now] { lobbyPeers[index]->update(now); });
        }

        outbox->flush(now);
    }

    updating = false;
    removedPlaces.clear();
    removedPeers.clear();
    if (ending) {
        raised.attempt([this] { finish(*std::exchange(ending, std::nullopt)); });
    }

    raised.add(std::exchange(failures, {}));
    raised.raise();
    return heard || hasEvents();
}

// The peer tells that its connection failed, while a server that takes the connection and never answers keeps it silent. A server that keeps the places of the player no longer has nothing to come back to.
void LobbyConnection::endWait() {
    if (state == State::Reconnecting && !ending && time - lostAt >= resumeWindow) {
        ending = kEnded;
        return;
    }

    if (state != State::Connecting || ending) {
        return;
    }

    connectingSince = connectingSince.value_or(time);
    if (time - *connectingSince >= options.connectTimeout) {
        ending = {.code = Failure::Code::Timeout, .message = "The lobby server did not answer."};
    }
}

bool LobbyConnection::hasEvents() const noexcept {
    return std::ranges::any_of(lobbyPeers, [](const std::unique_ptr<LobbyPeer>& held) { return held->hasEvents(); });
}

void LobbyConnection::close() {
    if (state == State::Open) {
        for (const std::uint32_t place : getPlaceNumbers()) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Leave, .place = place});
            sendWritten();
        }

        outbox->flush(time);
    }

    closing = true;
    finish({.code = Failure::Code::NotOpen, .message = "The app closed the connection to the lobby server."});
}

void LobbyConnection::hear(const Peer::Event& event) {
    if (ending) {
        return;
    }

    switch (event.kind) {
    case Peer::EventKind::Joined:
        greet(event.player);
        return;
    case Peer::EventKind::Left:
        if (state == State::Connecting) {
            ending = {.code = Failure::Code::Failed, .message = "The lobby server did not answer."};
        } else if (resumeWindow <= 0.0 || (serverMayReturn && !event.mayReturn)) {
            ending = kEnded;
        } else {
            serverMayReturn = event.mayReturn;
            loseServer();
        }

        return;
    case Peer::EventKind::Received:
        read(event.data, event.channel);
        return;
    }
}

// A connection that comes back is open again only once the server answered the greeting, since it tells of the places first.
void LobbyConnection::greet(std::uint32_t server) {
    serverMayReturn = false;
    if (state == State::Connecting) {
        state = State::Open;
    }

    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Hello, .member = number, .count = LobbyProtocol::kVersion, .text = options.playerName, .secret = secret});
    outbox->open(*peer, server, writer.getBytes());
}

// The server tells of every place that it kept before it answers, so the ones that still wait for that are gone.
void LobbyConnection::hearGreeting(std::uint32_t player, std::string value, double window, bool again) {
    number = player;
    secret = std::move(value);
    resumeWindow = window;
    if (state != State::Reconnecting) {
        return;
    }

    state = State::Open;
    for (const std::uint32_t place : getPlaceNumbers()) {
        if (const auto found = places.find(place); found != places.end() && found->second->isLost()) {
            found->second->detach(again ? kEnded : kForgotten);
        }
    }
}

void LobbyConnection::loseServer() {
    outbox->suspend();
    if (state == State::Reconnecting) {
        return;
    }

    state = State::Reconnecting;
    lostAt = time;
    while (!searches.empty()) {
        answerSearch(searches.begin()->first, {}, kEnded);
    }

    for (const std::uint32_t place : getPlaceNumbers()) {
        if (const auto found = places.find(place); found != places.end()) {
            found->second->loseServer(kEnded);
        }
    }
}

// The holders of the places let go of them while they hear what happened, so whoever walks through them takes their numbers first.
std::vector<std::uint32_t> LobbyConnection::getPlaceNumbers() const {
    std::vector<std::uint32_t> numbers;
    numbers.reserve(places.size());
    for (const auto& [place, held] : places) {
        numbers.push_back(place);
    }

    return numbers;
}

// The holder of a place may have let it go while the message was on its way, which then belongs to nobody.
void LobbyConnection::read(std::span<const std::byte> data, Peer::Channel channel) {
    try {
        if (LobbyProtocol::isRelay(data)) {
            const LobbyProtocol::RelayedMessage relayed = LobbyProtocol::readRelay(data);
            const auto place = places.find(relayed.place);
            if (place != places.end() && place->second->getPeer() != nullptr) {
                place->second->getPeer()->hear(relayed.station, channel, relayed.data);
            }

            return;
        }

        const LobbyProtocol::Message received = LobbyProtocol::read(data);
        if (received.kind == LobbyProtocol::Kind::Refused && received.place == 0) {
            ending = LobbyProtocol::describe(received.refusal);
            return;
        }

        if (received.kind == LobbyProtocol::Kind::Greeted) {
            hearGreeting(received.member, received.secret, received.window / kMillisecondsPerSecond, received.again);
            return;
        }

        if (received.kind == LobbyProtocol::Kind::Found) {
            std::vector<HaylenNetMatchmakerLobbyInfo> lobbies;
            lobbies.reserve(received.found.size());
            for (const LobbyProtocol::FoundLobby& lobby : received.found) {
                lobbies.push_back(MatchmakerClient::LobbyInfo::toC({.id = lobby.lobby, .memberCount = lobby.members, .maxMembers = lobby.maxMembers, .data = lobby.data}));
            }

            answerSearch(received.place, lobbies, std::nullopt);
            return;
        }

        if (received.kind == LobbyProtocol::Kind::Entered) {
            outbox->setRate(received.bytesPerSecond, time);
        }

        if (const auto place = places.find(received.place); place != places.end()) {
            place->second->hear(received);
        } else if (received.kind == LobbyProtocol::Kind::Resumed) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Leave, .place = received.place});
            sendWritten();
        }
    } catch (const std::invalid_argument&) {
        ending = {.code = Failure::Code::BadData, .message = "The lobby server sent a message that this version of Haylen does not understand."};
    }
}

void LobbyConnection::answerSearch(std::uint32_t request, std::span<const HaylenNetMatchmakerLobbyInfo> lobbies, const std::optional<Failure>& refused) {
    auto search = searches.extract(request);
    if (!search.empty()) {
        const std::string_view code = refused ? core::EnumNames<Failure::Code>::name(refused->code) : std::string_view();
        report(search.mapped(), MatchmakerClient::Found::toC({.lobbies = lobbies, .code = code, .message = refused ? refused->message : std::string_view()}).header);
    }
}

void LobbyConnection::report(const core::ContractCallback& listener, const HaylenStruct& arguments) {
    try {
        listener.invoke(arguments);
    } catch (const std::exception&) {
        failures.push_back(std::current_exception());
    }
}

void LobbyConnection::raiseFailures() {
    core::FailureList raised;
    raised.add(std::exchange(failures, {}));
    raised.raise();
}

// Whoever waits for an answer or holds a place hears the reason. The peers see the members leave that the server carried, and all of them once the app itself closed the connection, whose server then hears that the player leaves.
void LobbyConnection::finish(const Failure& reason) {
    if (state == State::Closed) {
        return;
    }

    if (updating) {
        ending = reason;
        return;
    }

    const std::shared_ptr<LobbyConnection> held = shared_from_this();
    const bool lost = state == State::Reconnecting;
    state = State::Closed;
    if (!closing) {
        failure = reason;
    }

    outbox->close();
    peer.reset();
    updating = true;
    while (!searches.empty()) {
        answerSearch(searches.begin()->first, {}, reason);
    }

    for (const std::uint32_t place : getPlaceNumbers()) {
        const auto found = places.find(place);
        if (found == places.end()) {
            continue;
        }

        if (lost && !closing) {
            found->second->detach(reason);
        } else {
            found->second->end(reason);
        }
    }

    updating = false;
    removedPlaces.clear();
    removedPeers.clear();
    lifetime.end();
    raiseFailures();
}

void LobbyConnection::requireOpen() const {
    if (state == State::Closed || ending) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The connection to the lobby server is closed. Connect to the server again.");
    }
}

// The callback belongs to the connection from the call on, so a refusal releases it as it throws.
LobbyClient LobbyConnection::hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& lobby) {
    core::ContractCallback callback(events);
    requireOpen();
    if (lobby.maxMembers == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A lobby holds at least one member.");
    }

    const core::Variant data = LobbyProtocol::checkData(lobby.data, "The data of a lobby");
    const core::Variant memberData = LobbyProtocol::checkData(lobby.memberData, "The data of a member");
    LobbyProtocol::checkVersion(lobby.appVersion);
    LobbyPlace& place = addPlace(std::move(callback), lobby.appVersion);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Host, .place = place.getNumber(), .count = lobby.maxMembers, .visibility = lobby.visibility, .version = std::string(lobby.appVersion), .data = data, .memberData = memberData});
    sendWritten();
    return place.getClient();
}

LobbyClient LobbyConnection::joinOrHostLobby(const core::Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& lobby) {
    core::ContractCallback callback(events);
    requireOpen();
    if (lobby.maxMembers == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A lobby holds at least one member.");
    }

    const core::Variant wanted = LobbyProtocol::checkData(filter, "The filter of a search");
    const core::Variant data = LobbyProtocol::checkData(lobby.data, "The data of a lobby");
    const core::Variant memberData = LobbyProtocol::checkData(lobby.memberData, "The data of a member");
    LobbyProtocol::checkVersion(lobby.appVersion);
    LobbyPlace& place = addPlace(std::move(callback), lobby.appVersion);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::JoinOrHost, .place = place.getNumber(), .count = lobby.maxMembers, .visibility = lobby.visibility, .version = std::string(lobby.appVersion), .data = data, .memberData = memberData, .filter = wanted});
    sendWritten();
    return place.getClient();
}

LobbyClient LobbyConnection::joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& join) {
    core::ContractCallback callback(events);
    requireOpen();
    if (lobby.empty() || lobby.size() > LobbyProtocol::kMaxTextSize || !core::Utf8::isValid(lobby)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The ID or the invite code of a lobby has from 1 to {} bytes of UTF-8.", LobbyProtocol::kMaxTextSize));
    }

    const core::Variant memberData = LobbyProtocol::checkData(join.memberData, "The data of a member");
    LobbyProtocol::checkVersion(join.appVersion);
    LobbyPlace& place = addPlace(std::move(callback), join.appVersion);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Join, .place = place.getNumber(), .text = std::string(lobby), .version = std::string(join.appVersion), .memberData = memberData});
    sendWritten();
    return place.getClient();
}

void LobbyConnection::findLobbies(const MatchmakerClient::SearchOptions& search, HaylenCallback done) {
    core::ContractCallback callback(done);
    requireOpen();
    LobbyProtocol::checkVersion(search.appVersion);
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Find, .place = nextNumber, .version = std::string(search.appVersion), .filter = LobbyProtocol::checkData(search.filter, "The filter of a search")});
    searches.emplace(nextNumber++, std::move(callback));
    sendWritten();
}

PeerClient LobbyConnection::openPeer(Peer::Role role, const core::Variant& transportOptions) {
    requireOpen();
    const core::Variant* lobby = transportOptions.getKind() == core::Variant::Kind::Map ? transportOptions.find("lobby") : nullptr;
    if (lobby == nullptr || lobby->getKind() != core::Variant::Kind::String || transportOptions.getKeys().size() != 1) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The peer of a lobby takes the ID of a lobby that the player entered in the option \"lobby\", and no other option.");
    }

    const auto found = std::ranges::find_if(places, [lobby](const auto& entry) { return entry.second->holds(lobby->getString()); });
    if (found == places.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The player is in no lobby with the ID \"{}\". Host or join the lobby first, and open its peer once the player entered.", lobby->getString()));
    }

    LobbyPlace& place = *found->second;
    if (place.getPeer() != nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The player holds a peer of this lobby already. Close it before another one opens.");
    }

    if (role == Peer::Role::Server && !place.isOwner()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "Only the owner of the lobby opens the peer of its server.");
    }

    std::shared_ptr<WebRtcSession> webRtc;
    if (options.direct && options.peerConnections.isPresent()) {
        webRtc = WebRtcSession::create(options.peerConnections, {.iceServers = options.iceServers, .localAddresses = options.localAddresses});
    }

    LobbyPeer& opened = *lobbyPeers.emplace_back(std::make_unique<LobbyPeer>(shared_from_this(), place, role, makeDirectSession(), std::move(webRtc)));
    place.setPeer(&opened);
    place.askForPeer();
    return opened.getClient();
}

std::shared_ptr<DirectSession> LobbyConnection::makeDirectSession() const {
    DirectSession::Options settings{.localAddresses = options.localAddresses};
    for (const WebRtcSession::IceServer& iceServer : options.iceServers) {
        WebRtcSession::IceServer& kept = settings.iceServers.emplace_back();
        std::ranges::copy_if(iceServer.urls, std::back_inserter(kept.urls), &DirectSession::isStunServer);
    }

    const bool reachable = options.localAddresses || std::ranges::any_of(settings.iceServers, [](const WebRtcSession::IceServer& server) { return !server.urls.empty(); });
    return options.direct && reachable && options.makeDirectSession ? options.makeDirectSession(std::move(settings)) : nullptr;
}

LobbyPlace& LobbyConnection::addPlace(core::ContractCallback events, std::string_view appVersion) {
    const std::uint32_t place = nextNumber++;
    return *places.emplace(place, std::make_unique<LobbyPlace>(shared_from_this(), place, std::move(events), appVersion)).first->second;
}

// The peer of the place stays with its holder, who sees every member leave.
void LobbyConnection::removePlace(LobbyPlace& place) noexcept {
    if (LobbyPeer* held = place.getPeer(); held != nullptr) {
        place.setPeer(nullptr);
        held->end();
    }

    if (!place.isEnded() && state != State::Closed) {
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Leave, .place = place.getNumber()});
        sendWritten();
    }

    auto removed = places.extract(place.getNumber());
    if (updating) {
        removedPlaces.push_back(std::move(removed.mapped()));
    }
}

void LobbyConnection::removePeer(LobbyPeer& lobbyPeer) noexcept {
    if (LobbyPlace* place = lobbyPeer.getPlace(); place != nullptr) {
        place->setPeer(nullptr);
        if (state != State::Closed && !place->isLost()) {
            LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::ClosePeer, .place = place->getNumber()});
            sendWritten();
        }
    }

    const auto found = std::ranges::find_if(lobbyPeers, [&lobbyPeer](const std::unique_ptr<LobbyPeer>& held) { return held.get() == &lobbyPeer; });
    std::unique_ptr<LobbyPeer> removed = std::move(*found);
    lobbyPeers.erase(found);
    if (updating) {
        removedPeers.push_back(std::move(removed));
    }
}

void LobbyConnection::sendWritten() {
    outbox->sendRequest(writer.getBytes());
}

void LobbyConnection::relay(std::uint32_t place, std::uint32_t station, Peer::Channel channel, std::span<const std::byte> header, std::span<const std::byte> data) {
    LobbyProtocol::writeRelay(writer, place, station, header, data);
    outbox->sendCarried(channel, writer.getBytes());
}

void LobbyConnection::requireRoom() const {
    if (!outbox->hasRoom()) {
        throw Failure::makeError(Failure::Code::Busy, std::format("More than {} bytes wait for the lobby server, which carries a bounded number of bytes for each player in a second, so it takes another message only once some of them left.", LobbyOutbox::kMaxWaitingBytes));
    }
}

// The messages of a lobby carry the headers of the server and of the peers, and an unreliable one fits in one packet of every transport.
std::uint64_t LobbyConnection::getMaxMessageSize(Peer::Channel channel) const noexcept {
    constexpr std::uint64_t kHeaders = LobbyProtocol::kRelayHeaderSize + LobbyPeer::kHeaderSize;
    const std::uint64_t most = channel == Peer::Channel::Unreliable ? kMaxUnreliableSize : kMaxReliableSize;
    const std::uint64_t carried = peer ? peer->getMaxMessageSize(channel) : most;
    return carried > kHeaders ? std::min(most, carried - kHeaders) : 0;
}

} // namespace haylen::net
