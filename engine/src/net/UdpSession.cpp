#include "haylen/net/UdpSession.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/NetworkAddress.hpp"
#include "net/PeerBacklog.hpp"
#include "net/PeerEvents.hpp"
#include "net/RateLimit.hpp"
#include "net/StunMessage.hpp"
#include "net/UdpBacklog.hpp"
#include "net/UdpCipher.hpp"
#include "net/UdpConnection.hpp"
#include "net/UdpGate.hpp"
#include "net/UdpHandshake.hpp"
#include "net/UdpProtocol.hpp"
#include "net/UdpSessionPeer.hpp"
#include "varn/crypto/CryptoPrimitives.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

std::shared_ptr<UdpSession> UdpSession::create(core::JobSystem& jobSystem, Options options) {
    static_assert(kMaxMessageSize == UdpConnection::kMaxMessageSize && kMaxUnreliableSize == UdpConnection::kMaxUnreliableSize);
    static_assert(std::is_same_v<Key, UdpProtocol::Key> && std::is_same_v<Key, UdpProtocol::Cookie> && ConnectToken::kMaxSize <= UdpProtocol::kMaxTokenSize);
    if (options.role == Peer::Role::Member) {
        throw std::invalid_argument("A UDP session takes the role \"server\" or \"client\".");
    }

    const bool client = options.role == Peer::Role::Client;
    if (client && options.host.empty()) {
        throw std::invalid_argument("A client of a UDP session needs the address of its server in \"host\".");
    }

    if (client && (options.port < 1 || options.port > 65535)) {
        throw std::invalid_argument(std::format("A client of a UDP session connects to a port from 1 to 65535, and {} is not one.", options.port));
    }

    if (options.port < 0 || options.port > 65535) {
        throw std::invalid_argument(std::format("A server of a UDP session binds a port from 0 to 65535, where 0 lets the system pick one, and {} is not one.", options.port));
    }

    if (options.maxMessageSize == 0 || options.maxMessageSize > kMaxMessageSize) {
        throw std::invalid_argument(std::format("A UDP session needs a largest message between 1 and {} bytes.", kMaxMessageSize));
    }

    if (options.maxConnections == 0) {
        throw std::invalid_argument("A server of a UDP session takes at least one client in \"maxConnections\".");
    }

    if (!std::isfinite(options.timeout) || options.timeout <= 0.0) {
        throw std::invalid_argument("A UDP session needs a timeout of more than 0 seconds.");
    }

    if (!std::isfinite(options.resumeWindow) || options.resumeWindow < 0.0) {
        throw std::invalid_argument("A UDP session needs a window to resume of 0 seconds or more, where 0 lets no player resume.");
    }

    if (!std::isfinite(options.maxHandshakesPerSecond) || options.maxHandshakesPerSecond <= 0.0 || !std::isfinite(options.maxPacketsPerSecond) || options.maxPacketsPerSecond <= 0.0) {
        throw std::invalid_argument("A UDP session needs rates of handshakes and packets above 0 per second.");
    }

    const bool serverOption = options.secretKey || options.tokenKey || !options.serverName.empty();
    if (client && serverOption) {
        throw std::invalid_argument("The options \"secretKey\", \"tokenKey\" and \"serverName\" belong to the server of a UDP session.");
    }

    if (!client && (options.serverKey || !options.token.empty())) {
        throw std::invalid_argument("The options \"serverKey\" and \"token\" belong to a client of a UDP session.");
    }

    if (options.tokenKey && (options.serverName.empty() || options.serverName.size() > ConnectToken::kMaxServerSize)) {
        throw std::invalid_argument(std::format("A server that checks connect tokens needs the name that its tokens name in \"serverName\", of 1 to {} bytes.", ConnectToken::kMaxServerSize));
    }

    if (options.token.size() > ConnectToken::kMaxSize) {
        throw std::invalid_argument(std::format("A connect token has at most {} bytes, and the token has {}.", ConnectToken::kMaxSize, options.token.size()));
    }

    return std::shared_ptr<UdpSession>(new UdpSession(jobSystem, std::move(options)));
}

UdpSession::KeyPair UdpSession::makeKeyPair() {
    KeyPair pair;
    pair.secretKey = UdpHandshake::makeRandomKey();
    pair.publicKey = UdpHandshake::getPublicKey(pair.secretKey);
    return pair;
}

UdpSession::UdpSession(core::JobSystem& jobSystem, Options settings) : jobs(jobSystem), options(std::move(settings)), events(std::make_unique<PeerEvents>()) {}

UdpSession::~UdpSession() = default;

Peer UdpSession::addPeer() {
    if (provider) {
        throw std::logic_error("A UDP session holds one peer at a time, which it already has.");
    }

    const bool hosting = options.role == Peer::Role::Server;
    stage = hosting ? Stage::Open : Stage::Connecting;
    nextPlayer = kServerPlayer + 1;
    gate = hosting ? std::make_unique<UdpGate>(UdpGate::Options{.tokenKey = options.tokenKey, .serverName = options.serverName, .maxHandshakesPerSecond = options.maxHandshakesPerSecond}) : nullptr;
    resume = 0;
    localPlayer = hosting ? kServerPlayer : 0;
    maxMessageSize = hosting ? options.maxMessageSize : 0;
    boundPort = options.port;
    open();
    if (!hosting) {
        startHandshake();
    }

    provider = std::make_unique<UdpSessionPeer>(shared_from_this());
    return Peer(provider->getClient());
}

int UdpSession::getPort() const noexcept {
    return socketOpened ? boundPort : 0;
}

// Hands the visitor a copy of the events, so events that arrive while it runs wait for the next reading.
void UdpSession::receive(core::FunctionRef<void(const Event&)> visitor) {
    const std::vector<Notice> reading = std::exchange(notices, {});
    for (const Notice& notice : reading) {
        visitor(Event{.kind = notice.kind, .code = notice.code, .message = notice.message});
    }
}

std::span<const std::byte> UdpSession::getTokenData(std::uint32_t player) {
    return getPlayer(player)->second.tokenData;
}

bool UdpSession::hasEvents() const noexcept {
    return !events->empty() || !notices.empty();
}

// A server binds the port it bound before, so its clients find it again, and a client binds a port that the system picks, on the family of the address of its server.
void UdpSession::open() {
    const bool hosting = options.role == Peer::Role::Server;
    const std::string everywhere = overV6 ? "::" : "0.0.0.0";
    UdpSocket::Options settings;
    settings.host = hosting && !options.host.empty() ? options.host : everywhere;
    settings.port = hosting ? boundPort : 0;
    settings.receiveBuffer = hosting ? std::optional(UdpSocket::kServerReceiveBuffer) : std::nullopt;
    settings.failureHint = options.failureHint;
    socketOpened = false;
    socketEnded = false;
    socket = std::make_unique<UdpSocket>(jobs, std::move(settings));

    // clang-format off
    std::ignore = socket->opened.connect([this] {
        socketOpened = true;
        boundPort = socket->getPort();
    });
    std::ignore = socket->received.connect([this](std::span<const std::uint8_t> bytes, std::string_view host, int port) {
        hear(bytes, host, port);
    });
    std::ignore = socket->failed.connect([this](const Failure& failure) {
        notices.push_back(Notice{.code = failure.code, .message = std::string(failure.message)});
    });
    std::ignore = socket->closed.connect([this] {
        socketEnded = true;
    });
    // clang-format on
}

void UdpSession::update(double time) {
    now = time;
    if (!socket || stage == Stage::Idle) {
        return;
    }

    socket->pump();
    if (stage == Stage::Ended) {
        return;
    }

    if (socketEnded) {
        recoverSocket();
    }

    expire();
    requestConnection();
    writeConnections();
}

void UdpSession::flush(double time) {
    now = time;
    if (stage == Stage::Open) {
        writeConnections();
    }

    if (socket) {
        socket->flush();
    }
}

void UdpSession::detach() noexcept {
    lookup.end();
    if (socket) {
        socket->detach();
    }

    socket.reset();
    remotes.clear();
    parked.clear();
    gate.reset();
    events->clear();
    notices.clear();
    stage = Stage::Ended;
}

// A socket that failed to receive opens again, and its connections go on, since they name their connection and not the address, while a socket that never bound ends the session with the failure that it reported.
void UdpSession::recoverSocket() {
    if (socketOpened) {
        open();
        return;
    }

    leaveAll();
}

void UdpSession::hear(std::span<const std::uint8_t> bytes, std::string_view host, int port) {
    if (stage == Stage::Ended) {
        return;
    }

    const std::span<const std::byte> packet = std::as_bytes(bytes);
    if (options.role == Peer::Role::Server) {
        hearServer(packet, host, port);
        return;
    }

    hearClient(packet, host, port);
}

// A packet of no kind, of no known connection or of the other role is not meant for the session, which ignores it.
void UdpSession::hearServer(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Kind> kind = UdpProtocol::readKind(packet);
    if (kind == UdpProtocol::Kind::Hello) {
        hearHello(packet, host, port);
        return;
    }

    if (const std::optional<StunMessage::Transaction> transaction = StunMessage::readRequest(packet)) {
        answerStun(*transaction, host, port);
        return;
    }

    hearSealed(packet, host, port);
}

// A request starts with a zero, which is no kind of the packets of a session. The server reads no name from it and keeps nothing of whoever sends it.
void UdpSession::answerStun(const StunMessage::Transaction& transaction, std::string_view host, int port) {
    const std::optional<NetworkAddress> address = NetworkAddress::parse(host);
    if (!options.stun || !address || !gate->takeStunRequest(host, now)) {
        return;
    }

    control.clear();
    StunMessage::writeAnswer(control, transaction, {.address = *address, .port = static_cast<std::uint16_t>(port)});
    answer(host, port);
}

// A client that went on to the next address of its server ignores the challenges and the refusals of an address that it asked before, while an accept that comes late still joins the server that sent it.
void UdpSession::hearClient(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Kind> kind = UdpProtocol::readKind(packet);
    const bool answers = kind == UdpProtocol::Kind::Challenge || kind == UdpProtocol::Kind::Refuse;
    const auto asked = std::ranges::find(servers, host);
    if (answers && asked != servers.end() && host != servers[server]) {
        return;
    }

    if (kind == UdpProtocol::Kind::Challenge) {
        hearChallenge(packet);
        return;
    }

    if (kind == UdpProtocol::Kind::Accept) {
        hearAccept(packet, host, port);
        return;
    }

    if (kind == UdpProtocol::Kind::Refuse) {
        hearRefuse(packet);
        return;
    }

    hearSealed(packet, {}, 0);
}

// The server keeps nothing of a hello until its cookie proves the address of the client, and refuses or accepts only those whose address the rate of handshakes leaves room for. A hello whose accept was lost comes again with the same ephemeral key, and the server repeats its accept. A client that asks to resume proves with the key to resume of its connection that it held it, and takes its player back from a connection that the server still holds or from one that fell silent within the window to resume.
void UdpSession::hearHello(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Hello> hello = UdpProtocol::readHello(packet);
    if (!hello) {
        return;
    }

    // clang-format off
    const auto refuse = [this, &hello, host, port](UdpProtocol::Refusal reason) {
        control.clear();
        UdpProtocol::writeRefuse(control, {.ephemeral = hello->ephemeral, .reason = reason});
        answer(host, port);
    };
    // clang-format on

    if (hello->version != UdpProtocol::kVersion) {
        refuse(UdpProtocol::Refusal::Version);
        return;
    }

    if (!gate->hasCookie(*hello, host, port, now)) {
        control.clear();
        UdpProtocol::writeChallenge(control, {.ephemeral = hello->ephemeral, .cookie = gate->makeCookie(hello->ephemeral, host, port, now)});
        answer(host, port);
        return;
    }

    if (!gate->takeHandshake(host, now)) {
        return;
    }

    for (const auto& [id, remote] : remotes) {
        if (remote.ephemeral == hello->ephemeral) {
            sendPacket(host, port, remote.accept);
            return;
        }
    }

    const bool staticKey = (hello->flags & UdpProtocol::kStaticKeyFlag) != 0;
    if (staticKey && !options.secretKey) {
        refuse(UdpProtocol::Refusal::NoServerKey);
        return;
    }

    const auto active = hello->resume != 0 ? remotes.find(hello->resume) : remotes.end();
    const auto held = hello->resume != 0 ? parked.find(hello->resume) : parked.end();
    if (hello->resume != 0) {
        const Key* key = active != remotes.end() ? &active->second.resumeKey : (held != parked.end() ? &held->second.resumeKey : nullptr);
        if (key == nullptr || !UdpHandshake::isEqual(hello->proof, UdpHandshake::makeProof(*key, hello->ephemeral))) {
            refuse(UdpProtocol::Refusal::Unknown);
            return;
        }
    }

    ConnectToken::Claims claims;
    if (hello->resume == 0 && gate->checksTokens()) {
        if (const std::optional<UdpProtocol::Refusal> refusal = gate->checkToken(hello->token, claims)) {
            refuse(*refusal);
            return;
        }
    }

    if (active == remotes.end() && remotes.size() >= options.maxConnections) {
        refuse(UdpProtocol::Refusal::Full);
        return;
    }

    std::uint32_t player = 0;
    std::vector<std::byte> tokenData;
    if (active != remotes.end()) {
        player = active->second.player;
        tokenData = std::move(active->second.tokenData);
        leave(active->first, true);
    } else if (held != parked.end()) {
        player = held->second.player;
        tokenData = std::move(held->second.tokenData);
        parked.erase(held);
    } else {
        player = nextPlayer++;
        tokenData = std::move(claims.data);
    }

    if (hello->resume == 0 && gate->checksTokens()) {
        gate->useToken(claims);
    }

    join(hello->ephemeral, staticKey, player, hello->resume != 0, std::move(tokenData), host, port);
}

// A challenge carries the cookie of the server for this address, which the next hello brings at once.
void UdpSession::hearChallenge(std::span<const std::byte> packet) {
    const std::optional<UdpProtocol::Challenge> challenge = UdpProtocol::readChallenge(packet);
    if (!challenge || stage != Stage::Connecting || challenge->ephemeral != ephemeralPublic) {
        return;
    }

    cookie = challenge->cookie;
    requests = 0;
    sendHello();
}

// An accept opens only under the keys that this client agreed with the server, so an accept that someone else forged opens never. An accept that names IDs a session cannot hold, or a largest message that no session carries, comes from no server of a session.
void UdpSession::hearAccept(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Accept> accept = UdpProtocol::readAccept(packet);
    if (!accept || stage != Stage::Connecting || accept->ephemeral != ephemeralPublic) {
        return;
    }

    const std::optional<Key> ephemeralShared = UdpHandshake::exchange(ephemeralSecret, accept->serverEphemeral);
    const std::optional<Key> staticShared = options.serverKey ? UdpHandshake::exchange(ephemeralSecret, *options.serverKey) : std::nullopt;
    if (!ephemeralShared || (options.serverKey && !staticShared)) {
        return;
    }

    const UdpHandshake::Keys keys = UdpHandshake::deriveKeys(*ephemeralShared, staticShared, ephemeralPublic, accept->serverEphemeral);
    std::array<std::byte, UdpProtocol::kWelcomeSize> opened{};
    if (!UdpHandshake::openWelcome(keys.server, packet.first(UdpProtocol::kAcceptSize - accept->sealed.size()), accept->sealed, opened)) {
        unopenedAccept = true;
        return;
    }

    const UdpProtocol::Welcome welcome = *UdpProtocol::readWelcome(opened);
    const bool players = welcome.player != 0 && welcome.server != 0 && welcome.player != welcome.server;
    const bool largest = welcome.maxMessageSize != 0 && welcome.maxMessageSize <= kMaxMessageSize;
    if (!players || !largest || welcome.connection == 0) {
        fail(Failure::Code::BadData, std::format("The server at \"{}\" is no server of a session of players, since its answer names IDs or a largest message that a session does not take.", describeServer()));
        return;
    }

    localPlayer = welcome.player;
    maxMessageSize = welcome.maxMessageSize;
    Remote& remote = remotes[welcome.connection];
    remote.connection = std::make_unique<UdpConnection>(welcome.connection, maxMessageSize, now);
    remote.backlog = std::make_unique<UdpBacklog>();
    remote.cipher = std::make_unique<UdpCipher>(keys.client, keys.server);
    remote.packets = std::make_unique<RateLimit>(options.maxPacketsPerSecond, now);
    remote.player = welcome.server;
    remote.resumeKey = keys.resume;
    remote.host = host;
    remote.port = port;
    stage = Stage::Open;
    events->addJoin(remote.player, {}, std::exchange(resume, 0) != 0);
}

void UdpSession::hearRefuse(std::span<const std::byte> packet) {
    const std::optional<UdpProtocol::Refuse> refusal = UdpProtocol::readRefuse(packet);
    if (!refusal || stage != Stage::Connecting || refusal->ephemeral != ephemeralPublic) {
        return;
    }

    const std::string described = describeServer();
    switch (refusal->reason) {
    case UdpProtocol::Refusal::Full:
        fail(Failure::Code::ServerFull, std::format("The server at \"{}\" holds as many players as it takes.", described));
        return;
    case UdpProtocol::Refusal::Version:
        fail(Failure::Code::VersionMismatch, std::format("The server at \"{}\" speaks another version of the protocol of sessions, so the app and the server need the same version of Haylen.", described));
        return;
    case UdpProtocol::Refusal::Unknown:
        fail(Failure::Code::SessionExpired, std::format("The server at \"{}\" no longer knows the player {}, whose time to join again ran out.", described, localPlayer));
        return;
    case UdpProtocol::Refusal::NoToken:
        fail(Failure::Code::TokenRequired, std::format("The server at \"{}\" takes only players with a connect token of its backend. Hand the session the token in \"token\".", described));
        return;
    case UdpProtocol::Refusal::BadToken:
        fail(Failure::Code::TokenInvalid, std::format("The server at \"{}\" refused the connect token, which does not carry the signature of its backend.", described));
        return;
    case UdpProtocol::Refusal::ExpiredToken:
        fail(Failure::Code::TokenExpired, std::format("The server at \"{}\" refused the connect token, which expired. Ask the backend for a new one.", described));
        return;
    case UdpProtocol::Refusal::OtherServer:
        fail(Failure::Code::TokenInvalid, std::format("The server at \"{}\" refused the connect token, which the backend issued for another server.", described));
        return;
    case UdpProtocol::Refusal::UsedToken:
        fail(Failure::Code::TokenUsed, std::format("The server at \"{}\" refused the connect token, which a player joined with before. Ask the backend for a new one.", described));
        return;
    case UdpProtocol::Refusal::NoServerKey:
        fail(Failure::Code::ServerMismatch, std::format("The server at \"{}\" has no static key, so the session cannot check it with the key in \"serverKey\".", described));
        return;
    }
}

// A sealed packet opens only under the keys of its connection and only once, no player of a server sends a probe, and the packets of a connection beyond its rate are dropped before they cost a decryption. A packet that the tag does not authenticate may come from anyone, so it ends nothing.
void UdpSession::hearSealed(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Sealed> header = UdpProtocol::readSealedHeader(packet);
    const bool meant = header && header->kind != UdpProtocol::Kind::Probe;
    const auto found = meant ? remotes.find(header->connection) : remotes.end();
    if (found == remotes.end() || !found->second.packets->hasRoom(now)) {
        return;
    }

    const std::optional<UdpCipher::Opened> opened = found->second.cipher->open(*header, packet);
    if (!opened) {
        return;
    }

    found->second.packets->take();
    if (header->kind == UdpProtocol::Kind::Disconnect && options.role == Peer::Role::Server) {
        leave(found->first, false);
        return;
    }

    if (header->kind == UdpProtocol::Kind::Disconnect) {
        end(Notice{.kind = EventKind::Closed, .message = std::format("The server at \"{}\" ended the session.", describeServer())});
        return;
    }

    hearData(found->first, found->second, opened->packet, opened->newest, host, port);
}

// A packet that breaks the form ends its connection, and the other side hears that it ended. A server follows a client to the address of the newest packet that opened, so a copy of an older packet that someone sends from another address moves nothing.
void UdpSession::hearData(std::uint64_t id, Remote& remote, std::span<const std::byte> packet, bool newest, std::string_view host, int port) {
    const std::uint32_t player = remote.player;
    try {
        // clang-format off
        remote.connection->read(packet, now, [this, player](Peer::Channel channel, std::span<const std::byte> data) {
            events->add(Peer::EventKind::Received, player, channel, data);
        });
        // clang-format on
    } catch (const std::invalid_argument& error) {
        sendDisconnect(id, remote);
        if (options.role == Peer::Role::Server) {
            leave(id, false);
            return;
        }

        fail(Failure::Code::BadData, std::format("The server at \"{}\" sent a packet that breaks the form of a session. {}", describeServer(), error.what()));
        return;
    }

    if (options.role == Peer::Role::Server && newest && (remote.port != port || remote.host != host)) {
        remote.host = host;
        remote.port = port;
    }
}

// The server agrees the keys of the connection with a new ephemeral key of its own, and with its static key when the client asked for it, and seals the welcome under them.
void UdpSession::join(const Key& ephemeral, bool staticKey, std::uint32_t player, bool returned, std::vector<std::byte> tokenData, std::string_view host, int port) {
    const KeyPair serverEphemeral = makeKeyPair();
    const std::optional<Key> ephemeralShared = UdpHandshake::exchange(serverEphemeral.secretKey, ephemeral);
    const std::optional<Key> staticShared = staticKey ? UdpHandshake::exchange(*options.secretKey, ephemeral) : std::nullopt;
    if (!ephemeralShared || (staticKey && !staticShared)) {
        return;
    }

    const UdpHandshake::Keys keys = UdpHandshake::deriveKeys(*ephemeralShared, staticShared, ephemeral, serverEphemeral.publicKey);
    const std::uint64_t id = makeId();
    Remote& remote = remotes[id];
    remote.connection = std::make_unique<UdpConnection>(id, options.maxMessageSize, now);
    remote.backlog = std::make_unique<UdpBacklog>();
    remote.cipher = std::make_unique<UdpCipher>(keys.server, keys.client);
    remote.packets = std::make_unique<RateLimit>(options.maxPacketsPerSecond, now);
    remote.player = player;
    remote.ephemeral = ephemeral;
    remote.resumeKey = keys.resume;
    remote.tokenData = std::move(tokenData);
    remote.host = host;
    remote.port = port;

    control.clear();
    UdpProtocol::writeWelcome(control, {.connection = id, .player = player, .server = kServerPlayer, .maxMessageSize = static_cast<std::uint32_t>(options.maxMessageSize)});
    std::array<std::byte, UdpProtocol::kWelcomeSize + UdpProtocol::kTagSize> sealed{};
    core::ByteWriter header;
    UdpProtocol::writeAccept(header, {.ephemeral = ephemeral, .serverEphemeral = serverEphemeral.publicKey, .sealed = {}});
    UdpHandshake::sealWelcome(keys.server, header.getBytes(), control.getBytes(), sealed);
    header.writeBytes(sealed);
    remote.accept.assign(header.getBytes().begin(), header.getBytes().end());

    events->addJoin(player, host, returned);
    sendPacket(host, port, remote.accept);
}

void UdpSession::answer(std::string_view host, int port) {
    sendPacket(host, port, control.getBytes());
}

// Every handshake of a client takes a new ephemeral key, which names the handshake in the answers of the server, so a new handshake starts without a cookie. It looks the server up again too, since a device that moved to another network may reach it at an address of another family.
void UdpSession::startHandshake() {
    const KeyPair pair = makeKeyPair();
    ephemeralSecret = pair.secretKey;
    ephemeralPublic = pair.publicKey;
    cookie = {};
    connectingSince.reset();
    requests = 0;
    unopenedAccept = false;
    lookUpServer();
}

// The name resolves once on the event loop of the engine, and every packet goes to the address, so none waits for a lookup. A lookup that started before this one answers nobody.
void UdpSession::lookUpServer() {
    lookup.end();
    lookup.restart();
    lastLookup = now;
    servers.clear();
    if (NetworkAddress::parse(options.host)) {
        servers.push_back(options.host);
        useServer(0);
        return;
    }

    lookingUp = true;
    // clang-format off
    auto found = [this, alive = lookup.getLifetime()](bool, std::vector<std::string> addresses, const varn::socket::Error& error) {
        if (alive.isEnded()) {
            return;
        }

        lookingUp = false;
        std::ranges::copy_if(addresses, std::back_inserter(servers), [](const std::string& text) { return NetworkAddress::parse(text).has_value(); });
        if (servers.empty()) {
            lookupFailure = error.message;
            return;
        }

        useServer(0);
    };
    // clang-format on
    varn::socket::SocketTransport::resolveAsync(jobs.getScheduler(), options.host, std::move(found));
}

// A socket reaches the addresses of its own family alone, so an address of the other one opens another socket.
void UdpSession::useServer(std::size_t index) {
    server = index;
    requests = 0;
    const bool v6 = NetworkAddress::parse(servers[index])->family == NetworkAddress::Family::V6;
    if (std::exchange(overV6, v6) != v6) {
        open();
    }
}

// A client asks again until its server answers, at each of its addresses in turn, and gives up once the timeout passed, or the window to resume when it asks for its player back.
void UdpSession::requestConnection() {
    if (stage != Stage::Connecting) {
        return;
    }

    if (!connectingSince) {
        connectingSince = now;
    }

    const double waited = now - *connectingSince;
    const double limit = resume != 0 ? options.resumeWindow : options.timeout;
    if (waited > limit && unopenedAccept && options.serverKey) {
        fail(Failure::Code::ServerMismatch, std::format("The server at \"{}\" answered with keys that do not open under the key in \"serverKey\", so it is not the server that the key names.", describeServer()));
        return;
    }

    if (waited > limit && resume != 0) {
        fail(Failure::Code::Timeout, std::format("The server at \"{}\" did not take the player {} back within {} seconds.", describeServer(), localPlayer, options.resumeWindow));
        return;
    }

    if (waited > limit) {
        const std::string reason = servers.empty() && !lookupFailure.empty() ? std::format(" The name of the server was not found. {}", lookupFailure) : std::string();
        fail(Failure::Code::Timeout, std::format("No server of a session answered at \"{}\" within {} seconds.{}", describeServer(), options.timeout, reason));
        return;
    }

    if (servers.empty()) {
        if (!lookingUp && now - lastLookup >= kLookupInterval) {
            lookUpServer();
        }

        return;
    }

    // The last request of an address has as long to be answered as the others.
    if (requests > 0 && now - lastRequest < kConnectInterval) {
        return;
    }

    if (servers.size() > 1 && requests >= kRequestsPerAddress) {
        cookie = {};
        useServer((server + 1) % servers.size());
    }

    if (socketOpened) {
        sendHello();
    }
}

// A hello that resumes proves that the client held its connection instead of bringing a token, which the server took once.
void UdpSession::sendHello() {
    UdpProtocol::Hello hello{.version = UdpProtocol::kVersion, .ephemeral = ephemeralPublic, .flags = static_cast<std::uint8_t>(options.serverKey ? UdpProtocol::kStaticKeyFlag : 0), .cookie = cookie, .resume = resume};
    if (resume != 0) {
        hello.proof = UdpHandshake::makeProof(resumeKey, ephemeralPublic);
    } else {
        hello.token = options.token;
    }

    control.clear();
    UdpProtocol::writeHello(control, hello);
    answer(servers[server], options.port);
    ++requests;
    lastRequest = now;
}

// A server keeps the player of a connection that fell silent for the window to resume, beyond as many places as connections lets the one that ends first go, and a client that fell silent asks its server for its player back in a new handshake.
void UdpSession::expire() {
    for (auto entry = parked.begin(); entry != parked.end();) {
        const auto place = entry++;
        if (place->second.until <= now) {
            dropPlace(place);
        }
    }

    for (auto entry = remotes.begin(); entry != remotes.end();) {
        const auto current = entry++;
        if (current->second.connection->getSilence(now) <= options.timeout) {
            continue;
        }

        if (options.role == Peer::Role::Server) {
            const bool resumable = options.resumeWindow > 0.0;
            if (resumable) {
                park(current->first);
            }

            leave(current->first, resumable);
            if (parked.size() > options.maxConnections) {
                dropPlace(std::ranges::min_element(parked, {}, [](const auto& held) { return held.second.until; }));
            }

            continue;
        }

        if (options.resumeWindow <= 0.0) {
            fail(Failure::Code::Timeout, std::format("The server at \"{}\" stopped answering for {} seconds.", describeServer(), options.timeout));
            return;
        }

        resume = current->first;
        resumeKey = current->second.resumeKey;
        stage = Stage::Connecting;
        leave(current->first, true);
        startHandshake();
        return;
    }
}

void UdpSession::writeConnection(Remote& remote) {
    remote.backlog->flush(*remote.connection);
    remote.connection->write(now, [this, &remote](std::span<const std::byte> packet) { sendPacket(remote.host, remote.port, remote.cipher->seal(packet)); });
}

void UdpSession::writeConnections() {
    for (auto& [id, remote] : remotes) {
        writeConnection(remote);
    }
}

// A packet is dropped while the socket is not open, as the network would drop it, and the connections send it again.
void UdpSession::sendPacket(std::string_view host, int port, std::span<const std::byte> packet) {
    if (!socket || socket->getState() != UdpSocket::State::Open) {
        return;
    }

    socket->send(host, port, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
}

// The copies are one sealed packet, so the other side opens the first that arrives and drops the rest as copies.
void UdpSession::sendDisconnect(std::uint64_t id, Remote& remote) {
    control.clear();
    control.writeInteger(static_cast<std::uint8_t>(UdpProtocol::Kind::Disconnect));
    control.writeInteger(id);
    const std::span<const std::byte> sealed = remote.cipher->seal(control.getBytes());
    for (int copy = 0; copy < kDisconnectCopies; ++copy) {
        sendPacket(remote.host, remote.port, sealed);
    }
}

// The server holds the place of a player whose connection fell silent, which may join again with its key.
void UdpSession::park(std::uint64_t id) {
    Remote& remote = remotes.at(id);
    parked[id] = Parked{.player = remote.player, .until = now + options.resumeWindow, .resumeKey = remote.resumeKey, .tokenData = std::move(remote.tokenData)};
}

// A player whose place goes is gone for good, which the peer hears after it heard that the player may return.
void UdpSession::dropPlace(std::map<std::uint64_t, Parked>::iterator place) {
    const std::uint32_t player = place->second.player;
    parked.erase(place);
    events->addLeave(player, false);
}

void UdpSession::leave(std::uint64_t id, bool mayReturn) {
    const auto found = remotes.find(id);
    const std::uint32_t player = found->second.player;
    remotes.erase(found);
    events->addLeave(player, mayReturn);
}

void UdpSession::fail(Failure::Code code, std::string text) {
    end(Notice{.code = code, .message = std::move(text)});
}

// A client whose session ended hears the server leave and reaches no player after, and its socket closes once the packets it sent left.
void UdpSession::end(Notice notice) {
    notices.push_back(std::move(notice));
    leaveAll();
    socket->close();
}

// A client that never joined hears its server leave too, and one that asked for its player back in vain hears that its server is gone for good.
void UdpSession::leaveAll() {
    const bool refused = std::exchange(resume, 0) != 0;
    if (localPlayer == 0 || refused) {
        events->add(Peer::EventKind::Left, kServerPlayer, Peer::Channel::ReliableOrdered, {});
    }

    for (const auto& [id, remote] : remotes) {
        events->add(Peer::EventKind::Left, remote.player, Peer::Channel::ReliableOrdered, {});
    }

    remotes.clear();
    stage = Stage::Ended;
}

std::uint64_t UdpSession::makeId() const {
    std::uint64_t id = 0;
    while (id == 0 || remotes.contains(id) || parked.contains(id)) {
        const std::string bytes = varn::crypto::CryptoPrimitives::randomBytes(sizeof(id));
        id = 0;
        for (const char byte : bytes) {
            id = (id << 8) | static_cast<std::uint8_t>(byte);
        }
    }

    return id;
}

std::map<std::uint64_t, UdpSession::Remote>::iterator UdpSession::getPlayer(std::uint32_t player) {
    for (auto entry = remotes.begin(); entry != remotes.end(); ++entry) {
        if (entry->second.player == player) {
            return entry;
        }
    }

    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The player {} does not reach the player {}.", getLocalPlayer(), player));
}

std::string UdpSession::describeServer() const {
    return std::format("{}:{}", options.host, options.port);
}

std::uint32_t UdpSession::getLocalPlayer() const noexcept {
    return localPlayer;
}

std::uint64_t UdpSession::getMaxMessageSize(Peer::Channel channel) const noexcept {
    return channel == Peer::Channel::Unreliable ? std::min(maxMessageSize, kMaxUnreliableSize) : maxMessageSize;
}

void UdpSession::send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    const auto found = getPlayer(player);
    const std::uint64_t largest = getMaxMessageSize(channel);
    if (data.size() > largest) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    Remote& remote = found->second;
    if (options.role == Peer::Role::Client || channel == Peer::Channel::Unreliable) {
        remote.connection->send(channel, data);
        return;
    }

    if (!remote.backlog->send(*remote.connection, channel, data)) {
        PeerBacklog::report(player);
        sendDisconnect(found->first, remote);
        leave(found->first, false);
    }
}

void UdpSession::receivePeer(HaylenSink sink) {
    events->read(sink);
}

Peer::Stats UdpSession::getStats(std::uint32_t player) {
    return getPlayer(player)->second.connection->getStats();
}

// The messages that wait leave once before the end, such as the reason why a server ends a player, and nothing sends again what the network loses of them. The other side hears the end at once, and this side hears the player leave.
void UdpSession::disconnect(std::uint32_t player) {
    const auto found = getPlayer(player);
    writeConnection(found->second);
    sendDisconnect(found->first, found->second);
    leave(found->first, false);
    if (options.role == Peer::Role::Client) {
        stage = Stage::Ended;
        socket->close();
    }
}

// Every other side hears the messages that wait and the end, the socket closes once those packets left, and destroying the provider ends the peer, which makes no call after that.
void UdpSession::remove() noexcept {
    for (auto& [id, remote] : remotes) {
        writeConnection(remote);
        sendDisconnect(id, remote);
    }

    lookup.end();
    lookup.restart();
    lookingUp = false;
    if (socket) {
        socket->close();
    }

    socket.reset();
    remotes.clear();
    parked.clear();
    gate.reset();
    events->clear();
    notices.clear();
    socketOpened = false;
    stage = Stage::Idle;
    provider.reset();
}

} // namespace haylen::net
