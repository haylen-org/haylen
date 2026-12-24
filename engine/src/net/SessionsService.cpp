#include "net/SessionsService.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "haylen/net/WebTransportServer.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "net/WebSocketProtocol.hpp"

namespace haylen::net {

template <std::invocable Call> auto SessionsService::checked(Call&& call) {
    try {
        return std::forward<Call>(call)();
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

template <typename Option, typename Value> void SessionsService::set(Option& option, Value value) {
    if (value != Value{}) {
        option = static_cast<Option>(value);
    }
}

template <typename Event> void SessionsService::forward(HaylenSink events, const Event& event) noexcept {
    const std::string_view kind = core::EnumNames<decltype(event.kind)>::name(event.kind);
    SessionClient::Event told{.kind = *core::EnumNames<SessionClient::EventKind>::fromName(kind), .code = event.code, .text = event.text};
    if constexpr (requires { event.player; }) {
        told.player = event.player;
    }

    write(events, told);
}

// A session over UDP, as a server or as a client.
class SessionsService::Udp final : public Held {
  public:
    Udp(SessionsService& owner, std::shared_ptr<UdpSession> value) noexcept : Held(owner), session(std::move(value)) {}

    [[nodiscard]] std::uint32_t getPort() noexcept override {
        return static_cast<std::uint32_t>(session->getPort());
    }
    [[nodiscard]] std::span<const std::byte> getTokenData(std::uint32_t player) override {
        return session->getTokenData(player);
    }
    void receive(HaylenSink events) noexcept override {
        session->receive([events](const UdpSession::Event& event) { forward(events, event); });
    }

  protected:
    [[nodiscard]] Peer open() override {
        return session->addPeer();
    }

  private:
    std::shared_ptr<UdpSession> session;
};

// A client over a WebSocket, which connects once its peer is added, so the welcome of the server always finds the peer.
class SessionsService::WebSocketClient final : public Held {
  public:
    WebSocketClient(SessionsService& owner, std::string address, WebSocket::Options settings) : Held(owner), url(std::move(address)), options(std::move(settings)) {
        static_cast<void>(WebSocketProtocol::parseAddress(url));
    }

    void receive(HaylenSink events) noexcept override {
        reading.clear();
        std::swap(notices, reading);
        for (const Notice& notice : reading) {
            write(events, {.kind = notice.kind, .code = notice.code, .text = notice.text});
        }
    }

  protected:
    // The socket of a peer that was released closes by itself, so another peer takes a new one.
    [[nodiscard]] Peer open() override {
        if (socket && socket->getState() != WebSocket::State::Closing && socket->getState() != WebSocket::State::Closed) {
            throw std::logic_error("A client of a WebSocket session holds one peer at a time, which it already has.");
        }

        listening.restart();
        socket = service.plugin.connectWebSocket(url, options);
        // clang-format off
        socket->failed.connect([this](const Failure& failure) {
            notices.push_back({.kind = SessionClient::EventKind::Failed, .code = failure.code, .text = std::string(failure.message)});
        }, {.owner = listening.getLifetime()});
        socket->closed.connect([this](int, std::string_view reason) {
            notices.push_back({.kind = SessionClient::EventKind::Closed, .text = std::string(reason)});
        }, {.owner = listening.getLifetime()});
        // clang-format on
        return socket->addPeer();
    }

  private:
    struct Notice {
        SessionClient::EventKind kind = SessionClient::EventKind::Failed;
        FailureCode code = FailureCode::Failed;
        std::string text;
    };

    std::string url;
    WebSocket::Options options;
    std::shared_ptr<WebSocket> socket;
    std::vector<Notice> notices;
    std::vector<Notice> reading;
    core::LifetimeSource listening;
};

// A server over WebSockets, whose failures `addPeer` raises.
class SessionsService::WebSocketHost final : public Held {
  public:
    WebSocketHost(SessionsService& owner, std::shared_ptr<WebSocketServer> value) noexcept : Held(owner), server(std::move(value)) {}

    [[nodiscard]] std::uint32_t getPort() noexcept override {
        return static_cast<std::uint32_t>(server->getPort());
    }

  protected:
    [[nodiscard]] Peer open() override {
        return server->addPeer();
    }

  private:
    std::shared_ptr<WebSocketServer> server;
};

// A session whose players reach each other directly, over WebRTC or over UDP.
class SessionsService::Signalled final : public Held {
  public:
    Signalled(SessionsService& owner, std::shared_ptr<SignalledSession> value, Peer::Role place, std::uint32_t local) noexcept : Held(owner), session(std::move(value)), role(place), player(local) {}

    void connect(std::uint32_t other) override {
        checked([&] { session->connect(other); });
    }
    void signal(std::uint32_t other, std::string_view text) override {
        checked([&] { session->signal(other, text); });
    }
    void receive(HaylenSink events) noexcept override {
        session->receive([events](const SignalledSession::Event& event) { forward(events, event); });
    }

  protected:
    [[nodiscard]] Peer open() override {
        return session->addPeer(role, player);
    }

  private:
    std::shared_ptr<SignalledSession> session;
    Peer::Role role;
    std::uint32_t player;
};

// A client over WebTransport.
class SessionsService::WebTransportClient final : public Held {
  public:
    WebTransportClient(SessionsService& owner, std::shared_ptr<WebTransportSession> value, std::uint32_t local) noexcept : Held(owner), session(std::move(value)), player(local) {}

    void receive(HaylenSink events) noexcept override {
        session->receive([events](const WebTransportSession::Event& event) { forward(events, event); });
    }

  protected:
    [[nodiscard]] Peer open() override {
        return session->addPeer(player);
    }

  private:
    std::shared_ptr<WebTransportSession> session;
    std::uint32_t player;
};

// A server over WebTransport.
class SessionsService::WebTransportHost final : public Held {
  public:
    WebTransportHost(SessionsService& owner, std::shared_ptr<WebTransportServer> value) noexcept : Held(owner), server(std::move(value)) {}

    [[nodiscard]] std::uint32_t getPort() noexcept override {
        return static_cast<std::uint32_t>(server->getPort());
    }
    [[nodiscard]] std::string_view getCertificateHash() noexcept override {
        hash = server->getCertificateHash();
        return hash;
    }
    void receive(HaylenSink events) noexcept override {
        server->receive([events](const WebTransportServer::Event& event) { forward(events, event); });
    }

  protected:
    [[nodiscard]] Peer open() override {
        return server->addPeer();
    }

  private:
    std::shared_ptr<WebTransportServer> server;
    std::string hash;
};

// The tools of the network measure, simulate and record the peer as they do those of the app.
PeerClient SessionsService::Held::addPeer() {
    Peer peer = checked([this] { return open(); });
    return service.plugin.getPeerWatch().watch(std::move(peer)).take();
}

std::uint32_t SessionsService::Held::getPort() noexcept {
    return 0;
}

std::string_view SessionsService::Held::getCertificateHash() noexcept {
    return {};
}

std::span<const std::byte> SessionsService::Held::getTokenData(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Only a server of a UDP session takes connect tokens.");
}

void SessionsService::Held::connect(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The players of this session meet at its server, so none connects to another one.");
}

void SessionsService::Held::signal(std::uint32_t, std::string_view) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The players of this session meet at its server, so they send each other no signals.");
}

void SessionsService::Held::receive(HaylenSink) noexcept {}

// Removing the session destroys this object.
void SessionsService::Held::release() noexcept {
    service.release(*this);
}

SessionsService::SessionsService(NetPlugin& owner) noexcept : plugin(owner) {}

SessionsService::~SessionsService() = default;

void SessionsService::stop() noexcept {
    sessions.clear();
}

SessionClient SessionsService::openUdp(const SessionsClient::UdpOptions& options) {
    if (!DirectSession::isSupported()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform gives an app no UDP socket, as the page of a browser gives none, so it opens no UDP session. Open a session over WebSockets, WebRTC or WebTransport there.");
    }

    checkRole(options.role, false);
    UdpSession::Options settings{.role = options.role, .host = std::string(options.host), .port = readPort(options.port)};
    set(settings.maxMessageSize, options.maxMessageSize);
    set(settings.maxClients, options.maxClients);
    set(settings.timeout, options.timeout);
    set(settings.resumeWindow, options.resumeWindow);
    settings.resumeWindow = std::max(settings.resumeWindow, 0.0);
    settings.secretKey = readKey(options.secretKey, "secretKey");
    settings.serverKey = readKey(options.serverKey, "serverKey");
    settings.tokenKey = readKey(options.tokenKey, "tokenKey");
    settings.serverName = options.serverName;
    settings.token.assign(options.token.begin(), options.token.end());
    set(settings.maxHandshakesPerSecond, options.maxHandshakesPerSecond);
    set(settings.maxPacketsPerSecond, options.maxPacketsPerSecond);
    settings.stun = !options.ignoresStun;
    return hold(checked([&] { return std::make_unique<Udp>(*this, plugin.createUdpSession(std::move(settings))); }));
}

SessionClient SessionsService::openWebSocket(const SessionsClient::WebSocketOptions& options) {
    checkRole(options.role, false);
    if (options.role == Peer::Role::Client) {
        WebSocket::Options settings;
        set(settings.maxMessageSize, options.maxMessageSize);
        set(settings.connectTimeout, options.connectTimeout);
        return hold(checked([&] { return std::make_unique<WebSocketClient>(*this, std::string(options.url), std::move(settings)); }));
    }

    WebSocketServer::Options settings{.port = readPort(options.port), .certificateFile = std::string(options.certificateFile), .keyFile = std::string(options.keyFile)};
    set(settings.host, options.host);
    set(settings.maxMessageSize, options.maxMessageSize);
    return hold(checked([&] { return std::make_unique<WebSocketHost>(*this, plugin.createWebSocketServer(settings)); }));
}

SessionClient SessionsService::openWebRtc(const SessionsClient::WebRtcOptions& options) {
    checkRole(options.role, true);
    WebRtcSession::Options settings{.localAddresses = options.localAddresses};
    for (const HaylenNetSessionsIceServer& item : options.iceServers) {
        const auto server = SessionsClient::IceServer::fromC(item);
        settings.iceServers.push_back({.urls = readTexts(server.urls), .username = std::string(server.username), .credential = std::string(server.credential)});
    }

    return hold(checked([&] { return std::make_unique<Signalled>(*this, plugin.createWebRtcSession(settings), options.role, options.player); }));
}

SessionClient SessionsService::openDirect(const SessionsClient::DirectOptions& options) {
    checkRole(options.role, true);
    DirectSession::Options settings{.stunServers = readTexts(options.stunServers), .localAddresses = options.localAddresses};
    set(settings.maxMessageSize, options.maxMessageSize);
    set(settings.timeout, options.timeout);
    set(settings.maxPacketsPerSecond, options.maxPacketsPerSecond);
    return hold(checked([&] { return std::make_unique<Signalled>(*this, plugin.createDirectSession(std::move(settings)), options.role, options.player); }));
}

SessionClient SessionsService::openWebTransport(const SessionsClient::WebTransportOptions& options) {
    checkRole(options.role, false);
    if (options.role == Peer::Role::Client) {
        WebTransportSession::Options settings{.url = std::string(options.url), .serverCertificateHashes = readTexts(options.serverCertificateHashes), .fallbackUrl = std::string(options.fallbackUrl)};
        set(settings.serverPlayer, options.serverPlayer);
        set(settings.keepAlive, options.keepAlive);
        settings.keepAlive = std::max(settings.keepAlive, 0.0F);
        return hold(checked([&] { return std::make_unique<WebTransportClient>(*this, plugin.createWebTransportSession(std::move(settings)), options.player); }));
    }

    WebTransportServer::Options settings{.port = readPort(options.port), .certificateFile = std::string(options.certificateFile), .keyFile = std::string(options.keyFile)};
    set(settings.host, options.host);
    set(settings.maxMessageSize, options.maxMessageSize);
    set(settings.maxConnections, options.maxConnections);
    settings.certificate = options.developmentCertificate ? WebTransportServer::Certificate::Development : WebTransportServer::Certificate::Files;
    set(settings.keepAlive, options.keepAlive);
    settings.keepAlive = std::max(settings.keepAlive, 0.0F);
    return hold(checked([&] { return std::make_unique<WebTransportHost>(*this, plugin.createWebTransportServer(std::move(settings))); }));
}

void SessionsService::write(HaylenSink events, const SessionClient::Event& event) noexcept {
    const HaylenNetSessionEvent item = SessionClient::Event::toC(event);
    events.write(events.user, &item);
}

// A plugin of C hands over any number as a role.
void SessionsService::checkRole(PeerClient::Role role, bool members) {
    const bool known = core::EnumNames<PeerClient::Role>::indexOf(role).has_value();
    if (!known || (!members && role == PeerClient::Role::Member)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, members ? "The session takes the role \"server\", \"client\" or \"member\"." : "The session takes the role \"server\" or \"client\".");
    }
}

int SessionsService::readPort(std::uint32_t port) {
    if (port > kMaxPort) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A session takes a port from 0 to {}, and {} is not one.", kMaxPort, port));
    }

    return static_cast<int>(port);
}

std::optional<UdpSession::Key> SessionsService::readKey(std::span<const std::byte> bytes, std::string_view name) {
    if (bytes.empty()) {
        return std::nullopt;
    }

    if (bytes.size() != kKeySize) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The key \"{}\" of a UDP session has {} bytes, and {} bytes are none.", name, kKeySize, bytes.size()));
    }

    UdpSession::Key key{};
    std::ranges::transform(bytes, key.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return key;
}

std::vector<std::string> SessionsService::readTexts(std::span<const HaylenString> texts) {
    std::vector<std::string> read;
    read.reserve(texts.size());
    for (const HaylenString& text : texts) {
        read.emplace_back(core::ContractValues::fromC(text));
    }

    return read;
}

SessionClient SessionsService::hold(std::unique_ptr<Held> session) {
    sessions.push_back(std::move(session));
    return sessions.back()->getClient();
}

void SessionsService::release(const Held& session) noexcept {
    std::erase_if(sessions, [&session](const std::unique_ptr<Held>& held) { return held.get() == &session; });
}

} // namespace haylen::net
