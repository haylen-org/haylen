#include "haylen/net/NetPlugin.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/ContractAnswer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/net/AuthenticatorsClient.hpp"
#include "haylen/net/ConnectTokensClient.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorChain.hpp"
#include "haylen/net/HttpInterceptorsClient.hpp"
#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/MatchmakersClient.hpp"
#include "haylen/net/PeersClient.hpp"
#include "haylen/net/SessionsClient.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/TransportsClient.hpp"
#include "net/ConnectTokensService.hpp"
#include "net/HttpService.hpp"
#include "net/LobbiesService.hpp"
#include "net/SessionsService.hpp"
#include "net/SharedPeers.hpp"
#include "net/SocketsService.hpp"

namespace haylen::net {

NetPlugin::NetPlugin() : transports(std::make_unique<core::NamedRegistry<TransportsProvider, TransportClient>>("transport", "store-network.Relay", TransportsClient::kName)), matchmakers(std::make_unique<core::NamedRegistry<MatchmakersProvider, MatchmakerClient>>("matchmaker", "store-network.Lobbies", MatchmakersClient::kName)), authenticators(std::make_unique<core::NamedRegistry<AuthenticatorsProvider, AuthenticatorClient>>("authenticator", "store-network.Account", AuthenticatorsClient::kName)), httpInterceptors(std::make_unique<core::NamedRegistry<HttpInterceptorsProvider, HttpInterceptorClient>>("HTTP interceptor", "game-services.SignIn", HttpInterceptorsClient::kName)), httpService(std::make_unique<HttpService>()), sessionsService(std::make_unique<SessionsService>(*this)), socketsService(std::make_unique<SocketsService>(*this)), lobbiesService(std::make_unique<LobbiesService>(*this)), connectTokensService(std::make_unique<ConnectTokensService>()), sharedPeers(std::make_unique<SharedPeers>()), watch(PeerWatch::create()) {}

NetPlugin::~NetPlugin() = default;

void NetPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net");
    definition.setName("Network");
    definition.provide(*this);
    definition.provide(SocketsClient::kName, socketsService->getObject());
    definition.provide(TransportsClient::kName, transports->getObject());
    definition.provide(SessionsClient::kName, sessionsService->getObject());
    definition.provide(LobbiesClient::kName, lobbiesService->getObject());
    definition.provide(ConnectTokensClient::kName, connectTokensService->getObject());
    definition.provide(PeersClient::kName, sharedPeers->getObject());
    definition.provide(MatchmakersClient::kName, matchmakers->getObject());
    definition.provide(AuthenticatorsClient::kName, authenticators->getObject());
    definition.provide(HttpClient::kName, httpService->getObject());
    definition.provide(HttpInterceptorsClient::kName, httpInterceptors->getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(core::TypesClient::kName, typesObject);
    definition.require(core::EventsClient::kName, eventsObject);
    definition.require(HttpInterceptorChain::kService, httpChainObject);
    definition.require(platform::NetworkClient::kName, networkObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::WebSocketsClient::kName, webSocketsObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::SocketsClient::kName, platformSocketsObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::PeerConnectionsClient::kName, peerConnectionsObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::WebTransportsClient::kName, webTransportsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&NetPlugin::pumpPlatform>(core::Stages::kPlatform);
    definition.hook<&NetPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&NetPlugin::endFrame>(core::Stages::kEndFrame);
}

void NetPlugin::start(core::Engine& engine) {
    const core::TypesClient types(typesObject);
    connectedType = SocketsClient::WebSocketConnected::addType(types);
    disconnectedType = SocketsClient::WebSocketDisconnected::addType(types);
    reconnectingType = SocketsClient::WebSocketReconnecting::addType(types);
    events = core::EventsClient(eventsObject);
    jobs = &engine.getJobs();
    appVersion = engine.getConfig().version;
    watch->update(getTime());
    network = platform::NetworkClient(networkObject);
    webSockets = platform::WebSocketsClient(webSocketsObject);
    platformSockets = platform::SocketsClient(platformSocketsObject);
    peerConnections = platform::PeerConnectionsClient(peerConnectionsObject);
    webTransports = platform::WebTransportsClient(webTransportsObject);
    const core::LifetimesClient lifetimes(lifetimesObject);
    transports->start(lifetimes);
    sharedPeers->start(lifetimes);
    matchmakers->start(lifetimes);
    authenticators->start(lifetimes);
    httpService->start(engine.getKernel(), *jobs, network.isPresent() ? std::string(network.getRequirement()) : std::string(), engine.getService<HttpInterceptorChain>());
    httpInterceptors->start(lifetimes);
    // clang-format off
    httpInterceptors->setAdding([this](std::string_view name, const core::NamedRegistry<HttpInterceptorsProvider, HttpInterceptorClient>::Entry& entry) {
        httpService->addInterceptor(entry.client, entry.lifetime);
        core::Log::info("The HTTP interceptor \"{}\" hears the HTTP requests of the app{}, besides the confidential ones of plugins.", name, entry.client.hearsContent() ? " and of its content" : "");
    });
    // clang-format on
}

Http& NetPlugin::getHttp() const {
    return httpService->getHttp();
}

Peer NetPlugin::openPeer(std::string_view transport, Peer::Role role, const core::Variant& options, const core::Lifetime& owner) {
    const auto entry = transports->resolve(transport);
    return watch->watch(Peer(entry.client.open(role, options)), entry.lifetime, owner);
}

core::Connection NetPlugin::addSharedPeer(std::string_view name, const Peer& peer, const core::Lifetime& owner) {
    return sharedPeers->add(name, peer.getClient(), watch->getPeerLifetime(peer.getClient()), owner);
}

std::optional<Peer> NetPlugin::findSharedPeer(std::string_view name) {
    const auto entry = sharedPeers->find(name);
    if (!entry) {
        return std::nullopt;
    }

    return watch->borrow(entry->client, entry->lifetime);
}

void NetPlugin::watchReplicator(const std::shared_ptr<StateReplicator>& replicator) {
    replicators.add(replicator);
}

void NetPlugin::forEachReplicator(core::FunctionRef<void(StateReplicator& replicator)> visitor) {
    replicators.forEach(visitor);
}

std::shared_ptr<Lobby> NetPlugin::hostLobby(std::string_view matchmaker, const Lobby::Options& options, const core::Lifetime& owner) {
    const auto entry = matchmakers->resolve(matchmaker);
    std::shared_ptr<Lobby> lobby = Lobby::host(entry.client, withVersion(options), entry.lifetime, owner);
    lobbies.push_back(lobby);
    return lobby;
}

std::shared_ptr<Lobby> NetPlugin::joinLobby(std::string_view matchmaker, std::string_view lobby, const Lobby::JoinOptions& options, const core::Lifetime& owner) {
    const auto entry = matchmakers->resolve(matchmaker);
    std::shared_ptr<Lobby> joined = Lobby::join(entry.client, lobby, withVersion(options), entry.lifetime, owner);
    lobbies.push_back(joined);
    return joined;
}

std::shared_ptr<Lobby> NetPlugin::joinOrHostLobby(std::string_view matchmaker, const core::Variant& filter, const Lobby::Options& options, const core::Lifetime& owner) {
    const auto entry = matchmakers->resolve(matchmaker);
    std::shared_ptr<Lobby> lobby = Lobby::joinOrHost(entry.client, filter, withVersion(options), entry.lifetime, owner);
    lobbies.push_back(lobby);
    return lobby;
}

void NetPlugin::findLobbies(std::string_view matchmaker, const MatchmakerClient::SearchOptions& options, core::Lifetime owner, std::function<void(const MatchmakerClient::Found&)> done) {
    const auto entry = matchmakers->resolve(matchmaker);
    // clang-format off
    core::ContractAnswer<MatchmakerClient::Found>::ask(*jobs, {.name = std::format("The matchmaker \"{}\"", matchmaker), .lifetime = entry.lifetime}, std::move(owner), [done = std::move(done)](const core::Result<const MatchmakerClient::Found*>& answer) {
        done(answer.isOk() ? *answer.getValue() : MatchmakerClient::Found{.code = answer.getFailure().code, .message = answer.getFailure().message});
    }, [&](HaylenCallback found) { entry.client.findLobbies(withVersion(options), found); });
    // clang-format on
}

// The two entries share an owner of their own, which ends as soon as the connection closes.
std::shared_ptr<LobbyConnection> NetPlugin::connectLobbies(std::string_view name, Peer peer, LobbyConnection::Options options, const core::Lifetime& owner) {
    if (stopping) {
        throw std::logic_error("The app stops, so it connects to no other lobby server.");
    }

    options.peerConnections = peerConnections;
    if (DirectSession::isSupported()) {
        options.makeDirectSession = [this](DirectSession::Options settings) { return createDirectSession(std::move(settings)); };
    }

    watch->setCarrier(peer);
    std::shared_ptr<LobbyConnection> connection = LobbyConnection::create(std::move(peer), options);
    const core::LifetimesClient lifetimes(lifetimesObject);
    const HaylenOwner entries = lifetimes.create({.parent = 0, .next = nullptr});
    try {
        static_cast<void>(matchmakers->add(name, connection->getMatchmaker(), entries));
        static_cast<void>(transports->add(name, connection->getTransport(), entries));
    } catch (...) {
        lifetimes.end(entries);
        throw;
    }

    // clang-format off
    static_cast<void>(connection->getLifetime().onEnd([lifetimes, entries] {
        lifetimes.end(entries);
    }));
    static_cast<void>(owner.onEnd([weak = std::weak_ptr<LobbyConnection>(connection)] {
        if (const std::shared_ptr<LobbyConnection> held = weak.lock()) {
            held->close();
        }
    }));
    // clang-format on
    lobbyConnections.push_back(connection);
    return connection;
}

std::shared_ptr<LobbyServer> NetPlugin::createLobbyServer(const LobbyServer::Options& options) {
    std::shared_ptr<LobbyServer> server = LobbyServer::create(options);
    lobbyServers.push_back(server);
    return server;
}

// An event of a lobby may run the code of a plugin that connects again, so the connections are updated by their places, and the ones that it adds wait for the next frame.
bool NetPlugin::updateLobbies(double now, core::FailureList& failures) {
    bool heard = false;
    std::erase_if(lobbyServers, [](const std::weak_ptr<LobbyServer>& server) { return server.expired(); });
    const std::size_t servers = lobbyServers.size();
    for (std::size_t index = 0; index < servers; ++index) {
        if (const std::shared_ptr<LobbyServer> held = lobbyServers[index].lock()) {
            failures.attempt([&] { heard = held->update(now) || heard; });
        }
    }

    const std::size_t count = lobbyConnections.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<LobbyConnection> held = lobbyConnections[index];
        failures.attempt([&] { heard = held->update(now) || heard; });
    }

    std::erase_if(lobbyConnections, [](const std::shared_ptr<LobbyConnection>& connection) { return connection->isOver(); });
    return heard;
}

void NetPlugin::signIn(std::string_view authenticator, const core::Variant& options, core::Lifetime owner, std::function<void(const AuthenticatorClient::SignIn&)> done) {
    const auto entry = authenticators->resolve(authenticator);
    // clang-format off
    core::ContractAnswer<AuthenticatorClient::SignIn>::ask(*jobs, {.name = std::format("The authenticator \"{}\"", authenticator), .lifetime = entry.lifetime}, std::move(owner), [done = std::move(done)](const core::Result<const AuthenticatorClient::SignIn*>& answer) {
        done(answer.isOk() ? *answer.getValue() : AuthenticatorClient::SignIn{.outcome = AuthenticatorClient::Outcome::Failed, .message = answer.getFailure().message});
    }, [&](HaylenCallback signedIn) { entry.client.signIn(options, signedIn); });
    // clang-format on
}

void NetPlugin::signOut(std::string_view authenticator) {
    authenticators->find(authenticator).signOut();
}

std::shared_ptr<WebSocket> NetPlugin::connectWebSocket(std::string url, WebSocket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    options.platformWebSockets = webSockets;
    auto socket = std::make_shared<WebSocket>(*jobs, std::move(url), std::move(options));
    publishEvents(*socket);
    sockets.push_back(socket);
    return socket;
}

std::shared_ptr<Socket> NetPlugin::connectSocket(std::string host, int port, Socket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    options.platformSockets = platformSockets;
    auto socket = std::make_shared<Socket>(*jobs, std::move(host), port, std::move(options));
    tcpSockets.push_back(socket);
    return socket;
}

std::shared_ptr<UdpSocket> NetPlugin::openUdpSocket(UdpSocket::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    auto socket = std::make_shared<UdpSocket>(*jobs, std::move(options));
    udpSockets.push_back(socket);
    return socket;
}

std::shared_ptr<WebRtcSession> NetPlugin::createWebRtcSession(const WebRtcSession::Options& options) {
    std::shared_ptr<WebRtcSession> session = WebRtcSession::create(peerConnections, options);
    webRtcSessions.push_back(session);
    return session;
}

std::shared_ptr<DirectSession> NetPlugin::createDirectSession(DirectSession::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    std::shared_ptr<DirectSession> session = DirectSession::create(*jobs, std::move(options));
    directSessions.push_back(session);
    return session;
}

std::shared_ptr<WebTransport> NetPlugin::connectWebTransport(std::string url, WebTransport::Options options) {
    std::shared_ptr<WebTransport> transport = WebTransport::connect(webTransports, std::move(url), std::move(options));
    webTransportConnections.push_back(transport);
    return transport;
}

std::shared_ptr<WebTransportSession> NetPlugin::createWebTransportSession(WebTransportSession::Options options) {
    std::shared_ptr<WebTransportSession> session = WebTransportSession::create(webTransports, std::move(options), [this](const std::string& url, const WebSocket::Reconnect& reconnect) { return connectWebSocket(url, {.reconnect = reconnect}); });
    webTransportSessions.push_back(session);
    return session;
}

std::shared_ptr<WebSocketServer> NetPlugin::createWebSocketServer(const WebSocketServer::Options& options) {
    std::shared_ptr<WebSocketServer> server = WebSocketServer::create(*jobs, options);
    webSocketServers.push_back(server);
    return server;
}

std::shared_ptr<WebTransportServer> NetPlugin::createWebTransportServer(WebTransportServer::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    std::shared_ptr<WebTransportServer> server = WebTransportServer::create(*jobs, options);
    webTransportServers.push_back(server);
    return server;
}

std::shared_ptr<UdpSession> NetPlugin::createUdpSession(UdpSession::Options options) {
    if (network.isPresent()) {
        options.failureHint = network.getRequirement();
    }

    std::shared_ptr<UdpSession> session = UdpSession::create(*jobs, std::move(options));
    udpSessions.push_back(session);
    return session;
}

double NetPlugin::getTime() noexcept {
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return elapsed.count();
}

// The socket drops these listeners when it closes, and the plugin drops them when it stops, so they never outlive the events of the engine.
void NetPlugin::publishEvents(WebSocket& socket) {
    const std::string url = socket.getUrl();
    // clang-format off
    socket.opened.connect([this, url, &socket] {
        static_cast<void>(SocketsClient::WebSocketConnected::emit(events, connectedType, {.url = url, .protocol = socket.getProtocol(), .next = nullptr}, ""));
    });
    socket.disconnected.connect([this, url](int code, std::string_view reason) {
        static_cast<void>(SocketsClient::WebSocketDisconnected::emit(events, disconnectedType, {.url = url, .code = code, .reason = reason, .next = nullptr}, ""));
    });
    socket.reconnecting.connect([this, url](int attempt, float delay) {
        static_cast<void>(SocketsClient::WebSocketReconnecting::emit(events, reconnectingType, {.url = url, .attempt = attempt, .delay = delay, .next = nullptr}, ""));
    });
    // clang-format on
}

void NetPlugin::stop(core::Engine&) {
    stopping = true;
    core::FailureList failures;
    for (const std::shared_ptr<LobbyConnection>& connection : lobbyConnections) {
        failures.attempt([&connection] { connection->close(); });
    }

    for (const std::weak_ptr<LobbyServer>& server : lobbyServers) {
        if (const std::shared_ptr<LobbyServer> held = server.lock()) {
            held->close();
        }
    }

    lobbyConnections.clear();
    lobbyServers.clear();
    for (const std::shared_ptr<WebSocket>& socket : sockets) {
        socket->dropListeners();
        socket->close();
        socket->detach();
    }

    for (const std::shared_ptr<Socket>& socket : tcpSockets) {
        socket->dropListeners();
        socket->detach();
    }

    for (const std::shared_ptr<UdpSocket>& socket : udpSockets) {
        socket->dropListeners();
        socket->detach();
    }

    for (const std::shared_ptr<WebTransport>& transport : webTransportConnections) {
        transport->detach();
    }

    for (const std::weak_ptr<WebSocketServer>& server : webSocketServers) {
        if (const std::shared_ptr<WebSocketServer> held = server.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<UdpSession>& session : udpSessions) {
        if (const std::shared_ptr<UdpSession> held = session.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<DirectSession>& session : directSessions) {
        if (const std::shared_ptr<DirectSession> held = session.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<WebTransportServer>& server : webTransportServers) {
        if (const std::shared_ptr<WebTransportServer> held = server.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<WebRtcSession>& session : webRtcSessions) {
        if (const std::shared_ptr<WebRtcSession> held = session.lock()) {
            held->detach();
        }
    }

    for (const std::weak_ptr<WebTransportSession>& session : webTransportSessions) {
        if (const std::shared_ptr<WebTransportSession> held = session.lock()) {
            held->detach();
        }
    }

    failures.attempt([this] { sharedPeers->stop(); });
    sessionsService->stop();
    socketsService->stop();
    lobbiesService->stop();
    transports->stop();
    matchmakers->stop();
    authenticators->stop();
    httpInterceptors->stop();
    httpService->stop();
    sockets.clear();
    tcpSockets.clear();
    udpSockets.clear();
    webTransportConnections.clear();
    webRtcSessions.clear();
    directSessions.clear();
    webTransportSessions.clear();
    webSocketServers.clear();
    webTransportServers.clear();
    udpSessions.clear();
    lobbies.clear();
    replicators.clear();
    failures.raise();
}

// Listeners run during the pump, so the sockets are pumped from a copy, and sockets they open wait for the next frame. The copy keeps its memory from frame to frame. The UDP sessions run no code of the app while they update, since their events wait for the reader of their peer.
// What a socket delivered may change what the app shows, which an app that redraws on change draws in the next frame.
void NetPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    pumping.assign(sockets.begin(), sockets.end());
    core::FailureList failures;
    bool delivered = false;
    for (const std::shared_ptr<WebSocket>& socket : pumping) {
        failures.attempt([&] { delivered = socket->pump() || delivered; });
    }

    pumpingTcp.assign(tcpSockets.begin(), tcpSockets.end());
    for (const std::shared_ptr<Socket>& socket : pumpingTcp) {
        failures.attempt([&] { delivered = socket->pump() || delivered; });
    }

    pumpingUdp.assign(udpSockets.begin(), udpSockets.end());
    for (const std::shared_ptr<UdpSocket>& socket : pumpingUdp) {
        failures.attempt([&] { delivered = socket->pump() || delivered; });
    }

    pumpingWebTransports.assign(webTransportConnections.begin(), webTransportConnections.end());
    for (const std::shared_ptr<WebTransport>& transport : pumpingWebTransports) {
        failures.attempt([&] { delivered = transport->pump() || delivered; });
    }

    const double now = getTime();
    for (const std::weak_ptr<UdpSession>& session : udpSessions) {
        if (const std::shared_ptr<UdpSession> held = session.lock()) {
            failures.attempt([&] { held->update(now); });
        }
    }

    for (const std::weak_ptr<DirectSession>& session : directSessions) {
        if (const std::shared_ptr<DirectSession> held = session.lock()) {
            failures.attempt([&] { held->update(now); });
        }
    }

    for (const std::weak_ptr<WebRtcSession>& session : webRtcSessions) {
        if (const std::shared_ptr<WebRtcSession> held = session.lock()) {
            failures.attempt([&] { held->update(now); });
        }
    }

    for (const std::weak_ptr<WebTransportSession>& session : webTransportSessions) {
        if (const std::shared_ptr<WebTransportSession> held = session.lock()) {
            failures.attempt([&] { held->pump(now); });
        }
    }

    delivered = updateLobbies(now, failures) || delivered;
    failures.attempt([&] { watch->update(now); });
    if (delivered || watch->hasWaiting() || hasSessionEvents()) {
        engine.requestRedraw();
    }

    pumping.clear();
    pumpingTcp.clear();
    pumpingUdp.clear();
    pumpingWebTransports.clear();
    std::erase_if(sockets, [](const std::shared_ptr<WebSocket>& socket) { return socket->getState() == WebSocket::State::Closed; });
    std::erase_if(tcpSockets, [](const std::shared_ptr<Socket>& socket) { return socket->getState() == Socket::State::Closed; });
    std::erase_if(udpSockets, [](const std::shared_ptr<UdpSocket>& socket) { return socket->getState() == UdpSocket::State::Closed; });
    std::erase_if(webTransportConnections, [](const std::shared_ptr<WebTransport>& transport) { return transport->getState() == WebTransport::State::Closed; });
    failures.raise();
}

void NetPlugin::endFrame(core::Engine&, const core::Plugin::StageContext&) {
    const double now = getTime();
    core::FailureList failures;
    for (const std::weak_ptr<UdpSession>& session : udpSessions) {
        if (const std::shared_ptr<UdpSession> held = session.lock()) {
            failures.attempt([&] { held->flush(now); });
        }
    }

    for (const std::weak_ptr<DirectSession>& session : directSessions) {
        if (const std::shared_ptr<DirectSession> held = session.lock()) {
            failures.attempt([&] { held->flush(now); });
        }
    }

    for (const std::weak_ptr<WebTransportServer>& server : webTransportServers) {
        if (const std::shared_ptr<WebTransportServer> held = server.lock()) {
            failures.attempt([&] { held->flush(); });
        }
    }

    // What the frame sent leaves with it, since the event loop turns only once in a frame, before the app updates.
    for (const std::shared_ptr<WebSocket>& socket : sockets) {
        socket->flush();
    }

    for (const std::shared_ptr<Socket>& socket : tcpSockets) {
        socket->flush();
    }

    for (const std::shared_ptr<UdpSocket>& socket : udpSockets) {
        socket->flush();
    }

    for (const std::weak_ptr<WebSocketServer>& server : webSocketServers) {
        if (const std::shared_ptr<WebSocketServer> held = server.lock()) {
            held->flush();
        }
    }

    failures.raise();
}

// The servers run no code of the app while they pump, since their events wait for the reader of their peer.
void NetPlugin::pumpPlatform(core::Engine& engine, const core::Plugin::StageContext&) {
    bool heard = false;
    core::FailureList failures;
    for (const std::weak_ptr<WebTransportServer>& server : webTransportServers) {
        if (const std::shared_ptr<WebTransportServer> held = server.lock()) {
            failures.attempt([&] { heard = held->pump() || heard; });
        }
    }

    for (const std::weak_ptr<WebSocketServer>& server : webSocketServers) {
        if (const std::shared_ptr<WebSocketServer> held = server.lock()) {
            failures.attempt([&] { held->pump(); });
        }
    }

    if (heard) {
        engine.requestRedraw();
    }

    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }

    failures.raise();
}

bool NetPlugin::hasSessionEvents() {
    std::erase_if(webRtcSessions, [](const std::weak_ptr<WebRtcSession>& session) { return session.expired(); });
    std::erase_if(directSessions, [](const std::weak_ptr<DirectSession>& session) { return session.expired(); });
    std::erase_if(webTransportSessions, [](const std::weak_ptr<WebTransportSession>& session) { return session.expired(); });
    std::erase_if(webSocketServers, [](const std::weak_ptr<WebSocketServer>& server) { return server.expired(); });
    std::erase_if(webTransportServers, [](const std::weak_ptr<WebTransportServer>& server) { return server.expired(); });
    std::erase_if(udpSessions, [](const std::weak_ptr<UdpSession>& session) { return session.expired(); });
    std::erase_if(lobbies, [](const std::weak_ptr<Lobby>& lobby) { return lobby.expired(); });
    // clang-format off
    const bool webRtc = std::ranges::any_of(webRtcSessions, [](const std::weak_ptr<WebRtcSession>& session) {
        const std::shared_ptr<WebRtcSession> held = session.lock();
        return held && held->hasEvents();
    });
    const bool direct = std::ranges::any_of(directSessions, [](const std::weak_ptr<DirectSession>& session) {
        const std::shared_ptr<DirectSession> held = session.lock();
        return held && held->hasEvents();
    });
    const bool webTransport = std::ranges::any_of(webTransportSessions, [](const std::weak_ptr<WebTransportSession>& session) {
        const std::shared_ptr<WebTransportSession> held = session.lock();
        return held && held->hasEvents();
    });
    const bool servers = std::ranges::any_of(webSocketServers, [](const std::weak_ptr<WebSocketServer>& server) {
        const std::shared_ptr<WebSocketServer> held = server.lock();
        return held && held->hasEvents();
    });
    const bool transportServers = std::ranges::any_of(webTransportServers, [](const std::weak_ptr<WebTransportServer>& server) {
        const std::shared_ptr<WebTransportServer> held = server.lock();
        return held && held->hasEvents();
    });
    const bool udp = std::ranges::any_of(udpSessions, [](const std::weak_ptr<UdpSession>& session) {
        const std::shared_ptr<UdpSession> held = session.lock();
        return held && held->hasEvents();
    });
    const bool lobbyEvents = std::ranges::any_of(lobbies, [](const std::weak_ptr<Lobby>& lobby) {
        const std::shared_ptr<Lobby> held = lobby.lock();
        return held && held->hasEvents();
    });
    // clang-format on
    return webRtc || direct || webTransport || servers || transportServers || udp || lobbyEvents;
}

bool NetPlugin::isMoving() const {
    const bool webSocketsMove = std::ranges::any_of(sockets, [](const std::shared_ptr<WebSocket>& socket) { return socket->getBufferedAmount() > 0; });
    const bool socketsMove = std::ranges::any_of(tcpSockets, [](const std::shared_ptr<Socket>& socket) { return socket->getBufferedAmount() > 0; });
    const bool udpSocketsMove = std::ranges::any_of(udpSockets, [](const std::shared_ptr<UdpSocket>& socket) { return socket->getBufferedAmount() > 0; });
    const bool webTransportsMove = std::ranges::any_of(webTransportConnections, [](const std::shared_ptr<WebTransport>& transport) { return transport->getBufferedAmount() > 0; });
    return webSocketsMove || socketsMove || udpSocketsMove || webTransportsMove;
}

} // namespace haylen::net
