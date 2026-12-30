#include "net/SessionsService.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"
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
#include "net/ContractArguments.hpp"
#include "net/WebSocketProtocol.hpp"

namespace haylen::net {

template <typename Event> void SessionsService::forward(HaylenSink events, const Event& event) noexcept {
    const std::string_view kind = core::EnumNames<decltype(event.kind)>::name(event.kind);
    SessionClient::Event told{.kind = *core::EnumNames<SessionClient::EventKind>::fromName(kind), .code = event.code, .message = event.message};
    if constexpr (requires { event.player; }) {
        told.player = event.player;
        told.text = event.text;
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
        const auto held = session;
        held->receive([events](const UdpSession::Event& event) { forward(events, event); });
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
        const std::vector<Notice> heard = std::exchange(notices, {});
        for (const Notice& notice : heard) {
            write(events, {.kind = notice.kind, .code = notice.code, .message = notice.message});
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
            notices.push_back({.kind = SessionClient::EventKind::Failed, .code = failure.code, .message = std::string(failure.message)});
        }, {.owner = listening.getLifetime()});
        socket->reconnecting.connect([this](int, float) {
            notices.push_back({.kind = SessionClient::EventKind::Reconnecting, .message = "The connection to the server ended."});
        }, {.owner = listening.getLifetime()});
        socket->closed.connect([this](int, std::string_view reason) {
            notices.push_back({.kind = SessionClient::EventKind::Closed, .message = std::string(reason)});
        }, {.owner = listening.getLifetime()});
        // clang-format on
        return socket->addPeer();
    }

  private:
    struct Notice {
        SessionClient::EventKind kind = SessionClient::EventKind::Failed;
        FailureCode code = FailureCode::Failed;
        std::string message;
    };

    std::string url;
    WebSocket::Options options;
    std::shared_ptr<WebSocket> socket;
    std::vector<Notice> notices;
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
        ContractArguments::checked([&] { session->connect(other); });
    }
    void signal(std::uint32_t other, std::string_view text) override {
        ContractArguments::checked([&] { session->signal(other, text); });
    }
    void receive(HaylenSink events) noexcept override {
        const auto held = session;
        held->receive([events](const SignalledSession::Event& event) { forward(events, event); });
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

class SessionsService::WebTransportClient final : public Held {
  public:
    WebTransportClient(SessionsService& owner, std::shared_ptr<WebTransportSession> value) noexcept : Held(owner), session(std::move(value)) {}

    void receive(HaylenSink events) noexcept override {
        const auto held = session;
        held->receive([events](const WebTransportSession::Event& event) { forward(events, event); });
    }

  protected:
    [[nodiscard]] Peer open() override {
        return session->addPeer();
    }

  private:
    std::shared_ptr<WebTransportSession> session;
};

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
        const auto held = server;
        held->receive([events](const WebTransportServer::Event& event) { forward(events, event); });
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
    Peer peer = ContractArguments::checked([this] { return open(); });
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

KeyPair SessionsService::makeKeyPair() {
    keys = UdpSession::makeKeyPair();
    return {.secretKey = std::as_bytes(std::span(keys.secretKey)), .publicKey = std::as_bytes(std::span(keys.publicKey))};
}

SessionClient SessionsService::openUdp(const SessionsClient::UdpOptions& options) {
    if (!DirectSession::isSupported()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform gives an app no UDP socket, as the page of a browser gives none, so it opens no UDP session. Open a session over WebSockets, WebRTC or WebTransport there.");
    }

    checkRole(options.role, false);
    UdpSession::Options settings{.role = options.role, .host = std::string(options.host), .port = ContractArguments::readPort(options.port)};
    ContractArguments::set(settings.maxMessageSize, options.maxMessageSize);
    ContractArguments::set(settings.maxConnections, options.maxConnections);
    ContractArguments::set(settings.timeout, options.timeout);
    ContractArguments::set(settings.resumeWindow, options.resumeWindow);
    settings.resumeWindow = std::max(settings.resumeWindow, 0.0);
    settings.secretKey = readKey(options.secretKey, "secretKey");
    settings.serverKey = readKey(options.serverKey, "serverKey");
    settings.tokenKey = readKey(options.tokenKey, "tokenKey");
    settings.serverName = options.serverName;
    settings.token.assign(options.token.begin(), options.token.end());
    ContractArguments::set(settings.maxHandshakesPerSecond, options.maxHandshakesPerSecond);
    ContractArguments::set(settings.maxPacketsPerSecond, options.maxPacketsPerSecond);
    settings.stun = !options.ignoresStun;
    return hold(ContractArguments::checked([&] { return std::make_unique<Udp>(*this, plugin.createUdpSession(std::move(settings))); }));
}

SessionClient SessionsService::openWebSocket(const SessionsClient::WebSocketOptions& options) {
    checkRole(options.role, false);
    if (options.role == Peer::Role::Client) {
        WebSocket::Options settings;
        ContractArguments::set(settings.maxMessageSize, options.maxMessageSize);
        ContractArguments::set(settings.connectTimeout, options.connectTimeout);
        settings.reconnect = ContractArguments::readReconnect(options.reconnect);
        return hold(ContractArguments::checked([&] { return std::make_unique<WebSocketClient>(*this, std::string(options.url), std::move(settings)); }));
    }

    WebSocketServer::Options settings{.port = ContractArguments::readPort(options.port), .certificateFile = std::string(options.certificateFile), .keyFile = std::string(options.keyFile)};
    ContractArguments::set(settings.host, options.host);
    ContractArguments::set(settings.maxMessageSize, options.maxMessageSize);
    ContractArguments::set(settings.maxConnections, options.maxConnections);
    ContractArguments::set(settings.keepAlive, options.keepAlive);
    settings.keepAlive = std::max(settings.keepAlive, 0.0F);
    ContractArguments::set(settings.resumeWindow, options.resumeWindow);
    settings.resumeWindow = std::max(settings.resumeWindow, 0.0);
    return hold(ContractArguments::checked([&] { return std::make_unique<WebSocketHost>(*this, plugin.createWebSocketServer(settings)); }));
}

SessionClient SessionsService::openWebRtc(const SessionsClient::WebRtcOptions& options) {
    checkRole(options.role, true);
    WebRtcSession::Options settings{.iceServers = ContractArguments::readIceServers(options.iceServers), .localAddresses = options.localAddresses};
    ContractArguments::set(settings.signalTimeout, options.signalTimeout);
    return hold(ContractArguments::checked([&] { return std::make_unique<Signalled>(*this, plugin.createWebRtcSession(settings), options.role, options.player); }));
}

SessionClient SessionsService::openDirect(const SessionsClient::DirectOptions& options) {
    checkRole(options.role, true);
    DirectSession::Options settings{.iceServers = ContractArguments::readIceServers(options.iceServers), .localAddresses = options.localAddresses};
    ContractArguments::set(settings.maxMessageSize, options.maxMessageSize);
    ContractArguments::set(settings.timeout, options.timeout);
    ContractArguments::set(settings.signalTimeout, options.signalTimeout);
    ContractArguments::set(settings.maxPacketsPerSecond, options.maxPacketsPerSecond);
    return hold(ContractArguments::checked([&] { return std::make_unique<Signalled>(*this, plugin.createDirectSession(std::move(settings)), options.role, options.player); }));
}

SessionClient SessionsService::openWebTransport(const SessionsClient::WebTransportOptions& options) {
    checkRole(options.role, false);
    if (options.role == Peer::Role::Client) {
        WebTransportSession::Options settings{.url = std::string(options.url), .serverCertificateHashes = ContractArguments::readTexts(options.serverCertificateHashes), .fallbackUrl = std::string(options.fallbackUrl)};
        settings.reconnect = ContractArguments::readReconnect(options.reconnect);
        ContractArguments::set(settings.keepAlive, options.keepAlive);
        settings.keepAlive = std::max(settings.keepAlive, 0.0F);
        return hold(ContractArguments::checked([&] { return std::make_unique<WebTransportClient>(*this, plugin.createWebTransportSession(std::move(settings))); }));
    }

    WebTransportServer::Options settings{.port = ContractArguments::readPort(options.port), .certificateFile = std::string(options.certificateFile), .keyFile = std::string(options.keyFile)};
    ContractArguments::set(settings.host, options.host);
    ContractArguments::set(settings.maxMessageSize, options.maxMessageSize);
    ContractArguments::set(settings.maxConnections, options.maxConnections);
    settings.certificate = options.developmentCertificate ? WebTransportServer::Certificate::Development : WebTransportServer::Certificate::Files;
    ContractArguments::set(settings.keepAlive, options.keepAlive);
    settings.keepAlive = std::max(settings.keepAlive, 0.0F);
    ContractArguments::set(settings.resumeWindow, options.resumeWindow);
    settings.resumeWindow = std::max(settings.resumeWindow, 0.0);
    return hold(ContractArguments::checked([&] { return std::make_unique<WebTransportHost>(*this, plugin.createWebTransportServer(std::move(settings))); }));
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

std::optional<UdpSession::Key> SessionsService::readKey(std::span<const std::byte> bytes, std::string_view name) {
    if (bytes.empty()) {
        return std::nullopt;
    }

    return ContractArguments::readKey(bytes, name);
}

SessionClient SessionsService::hold(std::unique_ptr<Held> session) {
    sessions.push_back(std::move(session));
    return sessions.back()->getClient();
}

void SessionsService::release(const Held& session) noexcept {
    std::erase_if(sessions, [&session](const std::unique_ptr<Held>& held) { return held.get() == &session; });
}

} // namespace haylen::net
