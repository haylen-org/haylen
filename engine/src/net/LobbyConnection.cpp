#include "haylen/net/LobbyConnection.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Utf8.hpp"
#include "net/LobbyMatchmaker.hpp"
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

    return std::shared_ptr<LobbyConnection>(new LobbyConnection(std::move(peer), options));
}

LobbyConnection::LobbyConnection(Peer value, const Options& settings) : options(settings), matchmaker(std::make_unique<LobbyMatchmaker>(*this)), transport(std::make_unique<LobbyTransport>(*this)), peer(std::move(value)) {}

LobbyConnection::~LobbyConnection() = default;

MatchmakerClient LobbyConnection::getMatchmaker() noexcept {
    return matchmaker->getClient();
}

TransportClient LobbyConnection::getTransport() noexcept {
    return transport->getClient();
}

bool LobbyConnection::update(double now) {
    if (state == State::Closed) {
        return false;
    }

    const std::shared_ptr<LobbyConnection> held = shared_from_this();
    updating = true;
    bool heard = false;
    core::FailureList raised;
    // clang-format off
    raised.attempt([this, &heard] {
        peer->receive([this, &heard](const Peer::Event& event) {
            hear(event);
            heard = true;
        });
    });
    // clang-format on

    if (!ending) {
        for (std::size_t index = 0; index < lobbyPeers.size(); ++index) {
            raised.attempt([this, index, now] { lobbyPeers[index]->update(now); });
        }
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

bool LobbyConnection::hasEvents() const noexcept {
    return std::ranges::any_of(lobbyPeers, [](const std::unique_ptr<LobbyPeer>& held) { return held->hasEvents(); });
}

void LobbyConnection::close() {
    finish("The app closed the connection to the lobby server.");
}

void LobbyConnection::hear(const Peer::Event& event) {
    if (ending) {
        return;
    }

    switch (event.kind) {
    case Peer::EventKind::Joined:
        server = event.player;
        state = State::Connected;
        LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Hello, .count = LobbyProtocol::kVersion, .text = options.playerName});
        sendWritten();
        for (const std::vector<std::byte>& bytes : waiting) {
            writer.clear();
            writer.writeBytes(bytes);
            sendWritten();
        }

        waiting.clear();
        return;
    case Peer::EventKind::Left:
        ending = state == State::Connecting ? "The lobby server did not answer." : "The connection to the lobby server ended.";
        return;
    case Peer::EventKind::Received:
        read(event.data, event.channel);
        return;
    }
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

        if (received.kind == LobbyProtocol::Kind::Found) {
            std::vector<HaylenNetMatchmakerLobbyInfo> lobbies;
            lobbies.reserve(received.found.size());
            for (const LobbyProtocol::FoundLobby& lobby : received.found) {
                lobbies.push_back(MatchmakerClient::LobbyInfo::toC({.lobby = lobby.lobby, .members = lobby.members, .maxMembers = lobby.maxMembers, .data = lobby.data}));
            }

            answerSearch(received.place, lobbies, {});
            return;
        }

        if (const auto place = places.find(received.place); place != places.end()) {
            place->second->hear(received);
        }
    } catch (const std::invalid_argument&) {
        ending = "The lobby server sent a message that this version of Haylen does not understand.";
    }
}

void LobbyConnection::answerSearch(std::uint32_t request, std::span<const HaylenNetMatchmakerLobbyInfo> lobbies, std::string_view failure) {
    auto search = searches.extract(request);
    if (!search.empty()) {
        report(search.mapped(), MatchmakerClient::Found::toC({.lobbies = lobbies, .code = failure.empty() ? std::string_view() : core::Failure::kFailed, .message = failure}).header);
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

// Whoever waits for an answer or holds a place hears the reason, and the peers that reached members see them leave.
void LobbyConnection::finish(std::string reason) {
    if (state == State::Closed) {
        return;
    }

    if (updating) {
        ending = std::move(reason);
        return;
    }

    const std::shared_ptr<LobbyConnection> held = shared_from_this();
    state = State::Closed;
    message = std::move(reason);
    peer.reset();
    waiting.clear();
    updating = true;
    while (!searches.empty()) {
        answerSearch(searches.begin()->first, {}, message);
    }

    std::vector<std::uint32_t> numbers;
    for (const auto& [number, place] : places) {
        numbers.push_back(number);
    }

    for (const std::uint32_t number : numbers) {
        if (const auto place = places.find(number); place != places.end()) {
            place->second->end(message);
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
    LobbyPlace& place = addPlace(std::move(callback));
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Host, .place = place.getNumber(), .count = lobby.maxMembers, .visibility = lobby.visibility, .data = data});
    sendWritten();
    return place.getClient();
}

LobbyClient LobbyConnection::joinLobby(std::string_view lobby, HaylenCallback events) {
    core::ContractCallback callback(events);
    requireOpen();
    if (lobby.empty() || lobby.size() > LobbyProtocol::kMaxTextSize || !core::Utf8::isValid(lobby)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The ID or the invite code of a lobby has from 1 to {} bytes of UTF-8.", LobbyProtocol::kMaxTextSize));
    }

    LobbyPlace& place = addPlace(std::move(callback));
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Join, .place = place.getNumber(), .text = std::string(lobby)});
    sendWritten();
    return place.getClient();
}

void LobbyConnection::findLobbies(const core::Variant& filter, HaylenCallback done) {
    core::ContractCallback callback(done);
    requireOpen();
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::Find, .place = nextNumber, .data = LobbyProtocol::checkData(filter, "The filter of a search")});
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
    LobbyProtocol::write(writer, {.kind = LobbyProtocol::Kind::OpenPeer, .place = place.getNumber(), .ways = opened.getWays(), .role = role});
    sendWritten();
    return opened.getClient();
}

std::shared_ptr<DirectSession> LobbyConnection::makeDirectSession() const {
    DirectSession::Options settings{.localAddresses = options.localAddresses};
    for (const WebRtcSession::IceServer& iceServer : options.iceServers) {
        std::ranges::copy_if(iceServer.urls, std::back_inserter(settings.stunServers), &DirectSession::isStunServer);
    }

    const bool reachable = options.localAddresses || !settings.stunServers.empty();
    return options.direct && reachable && options.makeDirectSession ? options.makeDirectSession(std::move(settings)) : nullptr;
}

LobbyPlace& LobbyConnection::addPlace(core::ContractCallback events) {
    const std::uint32_t number = nextNumber++;
    return *places.emplace(number, std::make_unique<LobbyPlace>(shared_from_this(), number, std::move(events))).first->second;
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
        if (state != State::Closed) {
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

// The connection may have ended without this side having read it, and then its peer takes nothing and tells the end at the next update.
void LobbyConnection::sendWritten() {
    if (state == State::Connecting) {
        const std::span<const std::byte> bytes = writer.getBytes();
        waiting.emplace_back(bytes.begin(), bytes.end());
        return;
    }

    sendTo(Peer::Channel::ReliableOrdered);
}

void LobbyConnection::relay(std::uint32_t place, std::uint32_t station, Peer::Channel channel, std::span<const std::byte> header, std::span<const std::byte> data) {
    LobbyProtocol::writeRelay(writer, place, station, header, data);
    sendTo(channel);
}

void LobbyConnection::sendTo(Peer::Channel channel) {
    if (state != State::Connected || ending) {
        return;
    }

    try {
        peer->send(server, channel, writer.getBytes());
    } catch (const core::ContractError& error) {
        core::Log::debug("A message to the lobby server was lost: {}", error.what());
    }
}

// The messages of a lobby carry the headers of the server and of the peers, and an unreliable one fits in one packet of every transport.
std::uint64_t LobbyConnection::getMaxMessageSize(Peer::Channel channel) const noexcept {
    constexpr std::uint64_t kHeaders = LobbyProtocol::kRelayHeaderSize + 10;
    const std::uint64_t most = channel == Peer::Channel::Unreliable ? kMaxUnreliableSize : kMaxReliableSize;
    const std::uint64_t carried = peer ? peer->getMaxMessageSize(channel) : most;
    return carried > kHeaders ? std::min(most, carried - kHeaders) : 0;
}

} // namespace haylen::net
