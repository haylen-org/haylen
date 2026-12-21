#include "haylen/net/UdpSession.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "net/PeerEvents.hpp"
#include "net/UdpConnection.hpp"
#include "net/UdpProtocol.hpp"
#include "net/UdpSessionPeer.hpp"

namespace haylen::net {

std::shared_ptr<UdpSession> UdpSession::create(core::JobSystem& jobSystem, Options options) {
    static_assert(kMaxMessageSize == UdpConnection::kMaxMessageSize && kMaxUnreliableSize == UdpConnection::kMaxUnreliableSize);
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

    if (options.maxClients == 0) {
        throw std::invalid_argument("A server of a UDP session takes at least one client in \"maxClients\".");
    }

    if (!std::isfinite(options.timeout) || options.timeout <= 0.0) {
        throw std::invalid_argument("A UDP session needs a timeout of more than 0 seconds.");
    }

    if (!std::isfinite(options.resumeWindow) || options.resumeWindow < 0.0) {
        throw std::invalid_argument("A UDP session needs a window to resume of 0 seconds or more, where 0 lets no player resume.");
    }

    return std::shared_ptr<UdpSession>(new UdpSession(jobSystem, std::move(options)));
}

UdpSession::UdpSession(core::JobSystem& jobSystem, Options settings) : jobs(jobSystem), options(std::move(settings)), events(std::make_unique<PeerEvents>()), random(std::random_device{}()) {}

UdpSession::~UdpSession() = default;

Peer UdpSession::addPeer() {
    if (provider) {
        throw std::logic_error("A UDP session holds one peer at a time, which it already has.");
    }

    const bool server = options.role == Peer::Role::Server;
    stage = server ? Stage::Open : Stage::Connecting;
    nextPlayer = kServerPlayer + 1;
    token = makeId();
    resume = 0;
    requested = false;
    localPlayer = server ? kServerPlayer : 0;
    maxMessageSize = server ? options.maxMessageSize : 0;
    boundPort = options.port;
    open();
    provider = std::make_unique<UdpSessionPeer>(shared_from_this());
    return Peer(provider->getClient());
}

int UdpSession::getPort() const noexcept {
    return socketOpened ? boundPort : 0;
}

// Hands the visitor a copy of the events, so events that arrive while it runs wait for the next reading.
void UdpSession::receive(core::FunctionRef<void(const Event&)> visitor) {
    reading.clear();
    std::swap(notices, reading);
    for (const Notice& notice : reading) {
        visitor(Event{.kind = notice.kind, .text = notice.text});
    }
}

bool UdpSession::hasEvents() const noexcept {
    return !events->empty() || !notices.empty();
}

// A server binds the port it bound before, so its clients find it again, and a client binds a port that the system picks, on the family of the address of its server.
void UdpSession::open() {
    const bool server = options.role == Peer::Role::Server;
    UdpSocket::Options settings;
    settings.host = server ? (options.host.empty() ? "0.0.0.0" : options.host) : (options.host.find(':') != std::string::npos ? "::" : "0.0.0.0");
    settings.port = server ? boundPort : 0;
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
    std::ignore = socket->failed.connect([this](std::string_view text) {
        notify(EventKind::Failed, std::string(text));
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
}

void UdpSession::detach() noexcept {
    if (socket) {
        socket->detach();
    }

    socket.reset();
    remotes.clear();
    parked.clear();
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

    for (const auto& [id, remote] : remotes) {
        events->add(Peer::EventKind::Left, remote.player, Peer::Channel::ReliableOrdered, {});
    }

    remotes.clear();
    stage = Stage::Ended;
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

    hearClient(packet);
}

// A packet of no kind, of no known connection or of the other role is not meant for the session, which ignores it.
void UdpSession::hearServer(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Kind> kind = UdpProtocol::readKind(packet);
    if (kind == UdpProtocol::Kind::Connect) {
        hearConnect(packet, host, port);
        return;
    }

    if (kind != UdpProtocol::Kind::Data && kind != UdpProtocol::Kind::Disconnect) {
        return;
    }

    const std::optional<std::uint64_t> id = UdpProtocol::readConnection(packet);
    const auto found = id ? remotes.find(*id) : remotes.end();
    if (found == remotes.end()) {
        return;
    }

    if (kind == UdpProtocol::Kind::Disconnect) {
        leave(found->first, false);
        return;
    }

    hearData(found->first, found->second, packet, host, port);
}

void UdpSession::hearClient(std::span<const std::byte> packet) {
    const std::optional<UdpProtocol::Kind> kind = UdpProtocol::readKind(packet);
    if (kind == UdpProtocol::Kind::Accept) {
        hearAccept(packet);
        return;
    }

    if (kind == UdpProtocol::Kind::Refuse) {
        hearRefuse(packet);
        return;
    }

    if (kind != UdpProtocol::Kind::Data && kind != UdpProtocol::Kind::Disconnect) {
        return;
    }

    const std::optional<std::uint64_t> id = UdpProtocol::readConnection(packet);
    const auto found = id ? remotes.find(*id) : remotes.end();
    if (found == remotes.end()) {
        return;
    }

    if (kind == UdpProtocol::Kind::Disconnect) {
        end(EventKind::Closed, std::format("The server at \"{}\" ended the session.", describeServer()));
        return;
    }

    hearData(found->first, found->second, packet, {}, 0);
}

// A request whose answer was lost comes again with the same token, and the server repeats its answer. A client that asks to resume takes its player back, from a connection that the server still holds or from one that fell silent within the window to resume.
void UdpSession::hearConnect(std::span<const std::byte> packet, std::string_view host, int port) {
    const std::optional<UdpProtocol::Connect> connect = UdpProtocol::readConnect(packet);
    if (!connect) {
        return;
    }

    control.clear();
    if (connect->version != UdpProtocol::kVersion) {
        UdpProtocol::writeRefuse(control, {.token = connect->token, .reason = UdpProtocol::Refusal::Version});
        answer(host, port);
        return;
    }

    for (const auto& [id, remote] : remotes) {
        if (remote.token == connect->token) {
            sendAccept(id, remote);
            return;
        }
    }

    const auto active = connect->resume != 0 ? remotes.find(connect->resume) : remotes.end();
    const auto held = connect->resume != 0 ? parked.find(connect->resume) : parked.end();
    if (connect->resume != 0 && active == remotes.end() && held == parked.end()) {
        UdpProtocol::writeRefuse(control, {.token = connect->token, .reason = UdpProtocol::Refusal::Unknown});
        answer(host, port);
        return;
    }

    if (active == remotes.end() && remotes.size() >= options.maxClients) {
        UdpProtocol::writeRefuse(control, {.token = connect->token, .reason = UdpProtocol::Refusal::Full});
        answer(host, port);
        return;
    }

    std::uint32_t player = 0;
    if (active != remotes.end()) {
        player = active->second.player;
        leave(active->first, false);
    } else if (held != parked.end()) {
        player = held->second.player;
        parked.erase(held);
    } else {
        player = nextPlayer++;
    }

    join(connect->token, player, host, port);
}

// An answer that names IDs a session cannot hold, or a largest message that no session carries, comes from no server of a session.
void UdpSession::hearAccept(std::span<const std::byte> packet) {
    const std::optional<UdpProtocol::Accept> accept = UdpProtocol::readAccept(packet);
    if (!accept || stage != Stage::Connecting || accept->token != token) {
        return;
    }

    const bool players = accept->player != 0 && accept->server != 0 && accept->player != accept->server;
    const bool largest = accept->maxMessageSize != 0 && accept->maxMessageSize <= kMaxMessageSize;
    if (!players || !largest || accept->connection == 0) {
        end(EventKind::Failed, std::format("The server at \"{}\" is no server of a session of players, since its answer names IDs or a largest message that a session does not take.", describeServer()));
        return;
    }

    localPlayer = accept->player;
    maxMessageSize = accept->maxMessageSize;
    Remote& server = remotes[accept->connection];
    server.connection = std::make_unique<UdpConnection>(accept->connection, maxMessageSize, now);
    server.player = accept->server;
    server.token = token;
    server.host = options.host;
    server.port = options.port;
    stage = Stage::Open;
    resume = 0;
    events->add(Peer::EventKind::Joined, server.player, Peer::Channel::ReliableOrdered, {});
}

void UdpSession::hearRefuse(std::span<const std::byte> packet) {
    const std::optional<UdpProtocol::Refuse> refusal = UdpProtocol::readRefuse(packet);
    if (!refusal || stage != Stage::Connecting || refusal->token != token) {
        return;
    }

    switch (refusal->reason) {
    case UdpProtocol::Refusal::Full:
        end(EventKind::Failed, std::format("The server at \"{}\" holds as many players as it takes.", describeServer()));
        return;
    case UdpProtocol::Refusal::Version:
        end(EventKind::Failed, std::format("The server at \"{}\" speaks another version of the protocol of sessions, so the app and the server need the same version of Haylen.", describeServer()));
        return;
    case UdpProtocol::Refusal::Unknown:
        end(EventKind::Failed, std::format("The server at \"{}\" no longer knows the player {}, whose time to join again ran out.", describeServer(), localPlayer));
        return;
    }
}

// A packet that breaks the form ends its connection, and the other side hears that it ended. A server follows a client to the address that its last packet came from.
void UdpSession::hearData(std::uint64_t id, Remote& remote, std::span<const std::byte> packet, std::string_view host, int port) {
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

        end(EventKind::Failed, std::format("The server at \"{}\" sent a packet that breaks the form of a session. {}", describeServer(), error.what()));
        return;
    }

    if (options.role == Peer::Role::Server && (remote.port != port || remote.host != host)) {
        remote.host = host;
        remote.port = port;
    }
}

void UdpSession::join(std::uint64_t clientToken, std::uint32_t player, std::string_view host, int port) {
    const std::uint64_t id = makeId();
    Remote& remote = remotes[id];
    remote.connection = std::make_unique<UdpConnection>(id, options.maxMessageSize, now);
    remote.player = player;
    remote.token = clientToken;
    remote.host = host;
    remote.port = port;
    events->add(Peer::EventKind::Joined, player, Peer::Channel::ReliableOrdered, {});
    sendAccept(id, remote);
}

void UdpSession::sendAccept(std::uint64_t id, const Remote& remote) {
    control.clear();
    UdpProtocol::writeAccept(control, {.token = remote.token, .connection = id, .player = remote.player, .server = kServerPlayer, .maxMessageSize = static_cast<std::uint32_t>(options.maxMessageSize)});
    answer(remote.host, remote.port);
}

void UdpSession::answer(std::string_view host, int port) {
    sendPacket(host, port, control.getBytes());
}

// A client asks again until its server answers, and gives up once the timeout passed, or the window to resume when it asks for its player back.
void UdpSession::requestConnection() {
    if (stage != Stage::Connecting || !socketOpened) {
        return;
    }

    if (!requested) {
        connectingSince = now;
    }

    const double limit = resume != 0 ? options.resumeWindow : options.timeout;
    if (now - connectingSince > limit && resume != 0) {
        end(EventKind::Failed, std::format("The server at \"{}\" did not take the player {} back within {} seconds.", describeServer(), localPlayer, options.resumeWindow));
        return;
    }

    if (now - connectingSince > limit) {
        end(EventKind::Failed, std::format("No server of a session answered at \"{}\" within {} seconds.", describeServer(), options.timeout));
        return;
    }

    if (requested && now - lastRequest < kConnectInterval) {
        return;
    }

    control.clear();
    UdpProtocol::writeConnect(control, token, resume);
    answer(options.host, options.port);
    requested = true;
    lastRequest = now;
}

// A server keeps the player of a connection that fell silent for the window to resume, and a client that fell silent asks its server for its player back in a new handshake.
void UdpSession::expire() {
    std::erase_if(parked, [this](const auto& entry) { return entry.second.until <= now; });

    for (auto entry = remotes.begin(); entry != remotes.end();) {
        const auto current = entry++;
        if (current->second.connection->getSilence(now) <= options.timeout) {
            continue;
        }

        if (options.role == Peer::Role::Server) {
            leave(current->first, true);
            continue;
        }

        if (options.resumeWindow <= 0.0) {
            end(EventKind::Failed, std::format("The server at \"{}\" stopped answering for {} seconds.", describeServer(), options.timeout));
            return;
        }

        resume = current->first;
        token = makeId();
        requested = false;
        stage = Stage::Connecting;
        leave(current->first, false);
        return;
    }
}

void UdpSession::writeConnections() {
    for (auto& [id, remote] : remotes) {
        const Remote& target = remote;
        remote.connection->write(now, [this, &target](std::span<const std::byte> packet) { sendPacket(target.host, target.port, packet); });
    }
}

// A packet is dropped while the socket is not open, as the network would drop it, and the connections send it again.
void UdpSession::sendPacket(std::string_view host, int port, std::span<const std::byte> packet) {
    if (!socket || socket->getState() != UdpSocket::State::Open) {
        return;
    }

    socket->send(host, port, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
}

void UdpSession::sendDisconnect(std::uint64_t id, const Remote& remote) {
    control.clear();
    UdpProtocol::writeDisconnect(control, id);
    for (int copy = 0; copy < kDisconnectCopies; ++copy) {
        answer(remote.host, remote.port);
    }
}

void UdpSession::notify(EventKind kind, std::string text) {
    notices.push_back(Notice{.kind = kind, .text = std::move(text)});
}

void UdpSession::leave(std::uint64_t id, bool resumable) {
    const auto found = remotes.find(id);
    const std::uint32_t player = found->second.player;
    if (resumable && options.resumeWindow > 0.0) {
        parked[id] = Parked{.player = player, .until = now + options.resumeWindow};
    }

    remotes.erase(found);
    events->add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {});
}

// A client whose session ended hears the server leave and reaches no player after, and its socket closes once the packets it sent left.
void UdpSession::end(EventKind kind, std::string text) {
    notify(kind, std::move(text));
    for (const auto& [id, remote] : remotes) {
        events->add(Peer::EventKind::Left, remote.player, Peer::Channel::ReliableOrdered, {});
    }

    remotes.clear();
    stage = Stage::Ended;
    socket->close();
}

std::uint64_t UdpSession::makeId() {
    std::uint64_t id = 0;
    while (id == 0 || remotes.contains(id) || parked.contains(id)) {
        id = random();
    }

    return id;
}

std::map<std::uint64_t, UdpSession::Remote>::iterator UdpSession::getPlayer(std::uint32_t player) {
    for (auto entry = remotes.begin(); entry != remotes.end(); ++entry) {
        if (entry->second.player == player) {
            return entry;
        }
    }

    throw std::invalid_argument(std::format("The player {} does not reach the player {}.", getLocalPlayer(), player));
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
        throw std::invalid_argument(std::format("A message of {} bytes is larger than the {} bytes that the channel \"{}\" carries.", data.size(), largest, core::EnumNames<Peer::Channel>::name(channel)));
    }

    found->second.connection->send(channel, data);
}

void UdpSession::receivePeer(HaylenSink sink) {
    events->read(sink);
}

Peer::Stats UdpSession::getStats(std::uint32_t player) {
    return getPlayer(player)->second.connection->getStats();
}

// The other side hears the end at once, and this side hears the player leave.
void UdpSession::disconnect(std::uint32_t player) {
    const auto found = getPlayer(player);
    sendDisconnect(found->first, found->second);
    leave(found->first, false);
    if (options.role == Peer::Role::Client) {
        stage = Stage::Ended;
        socket->close();
    }
}

// Every other side hears the end, the socket closes once those packets left, and destroying the provider ends the peer, which makes no call after that.
void UdpSession::remove() noexcept {
    for (const auto& [id, remote] : remotes) {
        sendDisconnect(id, remote);
    }

    if (socket) {
        socket->close();
    }

    socket.reset();
    remotes.clear();
    parked.clear();
    events->clear();
    notices.clear();
    socketOpened = false;
    stage = Stage::Idle;
    provider.reset();
}

} // namespace haylen::net
