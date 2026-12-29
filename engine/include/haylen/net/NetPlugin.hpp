#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorsProvider.hpp"
#include "haylen/net/DirectSession.hpp"
#include "haylen/net/Http.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"
#include "haylen/net/HttpInterceptorsProvider.hpp"
#include "haylen/net/Lobby.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/net/LobbyServer.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakersProvider.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "haylen/net/TransportClient.hpp"
#include "haylen/net/TransportsProvider.hpp"
#include "haylen/net/UdpSession.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/net/WebTransportServer.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "haylen/platform/NetworkClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/SocketsClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::core {
class FailureList;
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::net {

class ConnectTokensService;
class HttpService;
class LobbiesService;
class SessionsService;
class SharedPeers;
class SocketsService;

// Opens WebSockets, TCP sockets and UDP sockets and delivers their events at the start of every frame. The plugin keeps each socket alive until it closes, so an app can hold on to its listeners alone, and it closes whatever is still open when the app stops. Every socket publishes the events `WebSocketConnected`, `WebSocketDisconnected` and `WebSocketReconnecting` of `SocketsClient` with its address, and plugins of every language open and count sockets through `haylen.net.Sockets`.
// The plugin ends the connections of its WebSocket and WebTransport servers and of its sessions when the app stops, and an app that redraws on change updates once something reached one of them.
// The plugin reads `haylen.platform.Network` where the platform provides it: the failures of every socket end with the sentence that the platform reports while the project of the app lacks what network access needs, and a socket that the platform blocked, such as one that Local Network Protection of Android drops, fails with the reason the platform gives. Its WebSockets connect through `haylen.platform.WebSockets` where the platform provides it, such as the page of a browser. Its WebRTC sessions connect through `haylen.platform.PeerConnections` and its WebTransport sessions through `haylen.platform.WebTransports`, and an app that redraws on change updates once something reached one of them.
// The plugin provides `haylen.net.Transports`, `haylen.net.Matchmakers` and `haylen.net.Authenticators`, where plugins add their transports, matchmakers and authenticators by name, such as those of a store or a cloud service, which the app then reaches by those names.
// The plugin provides `haylen.net.Sessions`, through which plugins of every language open the sessions of the engine as a server, a client or a member, and `haylen.net.Peers`, where the app and its plugins share their peers by name.
// A `LobbyConnection` of the app joins the same registries under a name that the app picks, so the lobbies of its own server answer where those of a store do, and the plugin updates the connections and the lobby servers of the app after the peers that carry them.
// The plugin provides `haylen.net.Lobbies`, through which plugins of every language connect to a lobby server and open one, and `haylen.net.ConnectTokens`, which makes and reads the connect tokens of UDP sessions.
// The plugin owns the HTTP client of the engine, which the files of the network send through, and provides it to plugins of every language as `haylen.net.Http`, with `haylen.net.HttpInterceptors`, where plugins add by name the interceptors of the chain of `haylen.net.http`, which the requests of that client, of the scripts and of the content pass through, such as one that signs requests in.
// A plugin that replaces a part of the network provides or wraps a service of the contract, such as `haylen.net.Sockets`, under an id of its own.
class NetPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.net.Net";

    NetPlugin();
    ~NetPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Writes what the app sent on its UDP sessions in the frame, in the stage `haylen.stage.endFrame`.
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Pumps the WebTransport servers in the stage `haylen.stage.platform`, which runs at every refresh of the display, so their timers run in an app that redraws on change, and asks such an app for the next frame while what the plugin shows moves.
    void pumpPlatform(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] std::shared_ptr<WebSocket> connectWebSocket(std::string url, WebSocket::Options options = {});
    [[nodiscard]] std::shared_ptr<Socket> connectSocket(std::string host, int port, Socket::Options options = {});
    [[nodiscard]] std::shared_ptr<UdpSocket> openUdpSocket(UdpSocket::Options options = {});

    // Throws `core::ContractError` with `unsupported` on a platform without WebRTC connections.
    [[nodiscard]] std::shared_ptr<WebRtcSession> createWebRtcSession(const WebRtcSession::Options& options);

    // Makes a session of direct connections over UDP that the plugin updates at the start of every frame and flushes at its end, with the clock of the plugin. Throws `core::ContractError` with `unsupported` on a platform without UDP sockets, and `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<DirectSession> createDirectSession(DirectSession::Options options);

    // Opens a WebTransport session with a server of any protocol, which the plugin pumps until it closes. Throws `core::ContractError` with `unsupported` on a platform without a WebTransport client and for headers on one that sends none, and `std::invalid_argument` for an address, a hash or a header that it cannot use.
    [[nodiscard]] std::shared_ptr<WebTransport> connectWebTransport(std::string url, WebTransport::Options options = {});

    // Reaches the fallback address of the options over a WebSocket of the plugin where the platform has no WebTransport client. Throws `core::ContractError` with `unsupported` on a platform without a WebTransport client where the options name no fallback address.
    [[nodiscard]] std::shared_ptr<WebTransportSession> createWebTransportSession(WebTransportSession::Options options);

    // Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<WebSocketServer> createWebSocketServer(const WebSocketServer::Options& options);

    // Makes a WebTransport server that the plugin pumps at the start of every frame and flushes at its end. Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<WebTransportServer> createWebTransportServer(WebTransportServer::Options options);

    // Makes a UDP session that the plugin updates at the start of every frame and flushes at its end, with the clock of the plugin. Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<UdpSession> createUdpSession(UdpSession::Options options);

    // The watch of the peers of the app, which measures their connections, simulates a worse network and records matches. It follows every peer of `openPeer` and of a script, and C++ hands it the peers of the sessions that it makes itself, such as `getPeerWatch().watch(session->addPeer())`. The plugin moves its clock at the start of every frame.
    [[nodiscard]] PeerWatch& getPeerWatch() const noexcept {
        return *watch;
    }

    // Follows a replicator for as long as something else holds it, so the inspector of the debug tools lists its objects, as it does those of every replicator of a script.
    void watchReplicator(const std::shared_ptr<StateReplicator>& replicator);

    // Visits every followed replicator that still lives, in the order they were followed.
    void forEachReplicator(core::FunctionRef<void(StateReplicator& replicator)> visitor);

    // Opens a peer of the transport that a plugin added under the name, with the options that the transport documents, which the watch follows and which closes as its owner ends. Throws `core::ContractError` with `notFound` for a name that no transport holds, and with the failure of the transport when it refuses the role or the options.
    [[nodiscard]] Peer openPeer(std::string_view transport, Peer::Role role, const core::Variant& options, const core::Lifetime& owner = {});

    // Shares a peer with the plugins of the app under a name, such as `my-game.Match`, until the connection disconnects, the owner ends or the peer closes. Whoever shares the peer keeps it, and a message is read once, so either the app or the plugin calls `receive`. Throws `core::ContractError` with `invalid` for a name without an id and a dot or that another shared peer holds, and `std::invalid_argument` for a peer that `getPeerWatch` does not follow.
    core::Connection addSharedPeer(std::string_view name, const Peer& peer, const core::Lifetime& owner = {});

    // Finds the peer that a plugin or the app shares under the name, or nothing while nobody shares one. Letting go of the peer leaves the shared one open, and once it is shared no more, every player leaves the peer and a later `send` fails with the code `notOpen`.
    [[nodiscard]] std::optional<Peer> findSharedPeer(std::string_view name);

    // Hosts a lobby with the matchmaker that a plugin added under the name, joins one by its ID or its invite code, or joins a public one that the filter matches and hosts one when none has room, which the player leaves as the owner ends. Options without a version take the `version` of the app, since only players of the same version meet. Throws `core::ContractError` with `notFound` for a name that no matchmaker holds, and with the failure of the matchmaker when it refuses the lobby.
    [[nodiscard]] std::shared_ptr<Lobby> hostLobby(std::string_view matchmaker, const Lobby::Options& options, const core::Lifetime& owner = {});
    [[nodiscard]] std::shared_ptr<Lobby> joinLobby(std::string_view matchmaker, std::string_view lobby, const Lobby::JoinOptions& options, const core::Lifetime& owner = {});
    [[nodiscard]] std::shared_ptr<Lobby> joinOrHostLobby(std::string_view matchmaker, const core::Variant& filter, const Lobby::Options& options, const core::Lifetime& owner = {});

    // Searches the lobbies of the matchmaker whose data holds the values of the filter, for the `version` of the app when the options name none, and calls the function once on the frame thread while the owner lasts, with what it found or why the search failed, which stays valid while the function runs. A matchmaker that refuses the search, leaves the app or lets the call go fails the search. Throws `core::ContractError` with `notFound` for a name that no matchmaker holds.
    void findLobbies(std::string_view matchmaker, const MatchmakerClient::SearchOptions& options, core::Lifetime owner, std::function<void(const MatchmakerClient::Found&)> done);

    // Connects to a `LobbyServer` over the client peer and adds the connection to the matchmakers and the transports under the name, such as `my-game.Lobbies`, which `hostLobby`, `joinLobby`, `findLobbies` and `openPeer` then take. The plugin updates the connection until it closes, which its owner ends with itself, and then the name is free again. Throws `core::ContractError` with `invalid` for a name without an id and a dot or that another matchmaker or transport holds, and `std::invalid_argument` for options that `LobbyConnection::create` refuses.
    [[nodiscard]] std::shared_ptr<LobbyConnection> connectLobbies(std::string_view name, Peer peer, LobbyConnection::Options options, const core::Lifetime& owner);

    // Makes a lobby server that the plugin updates at the start of every frame. Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<LobbyServer> createLobbyServer(const LobbyServer::Options& options);

    // Signs the player in with the authenticator that a plugin added under the name, with the options that the authenticator documents, and calls the function once on the frame thread while the owner lasts, with how it ended, which stays valid while the function runs. An authenticator that refuses the options, leaves the app or lets the call go fails the sign-in. Throws `core::ContractError` with `notFound` for a name that no authenticator holds.
    void signIn(std::string_view authenticator, const core::Variant& options, core::Lifetime owner, std::function<void(const AuthenticatorClient::SignIn&)> done);
    void signOut(std::string_view authenticator);

    // The HTTP client of the engine, whose requests pass through the interceptors of `haylen.net.HttpInterceptors`. Throws `std::logic_error` before the plugin started.
    [[nodiscard]] Http& getHttp() const;

    // Counts the WebSockets and the TCP sockets that have not closed yet.
    [[nodiscard]] std::uint64_t getOpenSocketCount() const noexcept {
        return sockets.size() + tcpSockets.size();
    }

  private:
    // A socket with bytes that wait to be written keeps an app that redraws on change updating, so code that sends as fast as the connection carries sees the count fall.
    [[nodiscard]] bool isMoving() const;

    // The seconds of the steady clock that the UDP sessions measure their connections with.
    [[nodiscard]] static double getTime() noexcept;

    // Whether one of the WebRTC, direct, WebTransport or UDP sessions, the WebSocket or WebTransport servers or the lobbies of the app has events that its app has not read yet, which forgets the ones that the app let go.
    [[nodiscard]] bool hasSessionEvents();

    void publishEvents(WebSocket& socket);

    // Updates the lobby servers and the lobby connections, once the sessions that carry their peers read what arrived, and tells whether anything reached one of them.
    [[nodiscard]] bool updateLobbies(double now, core::FailureList& failures);

    // Names the version of the app where the options of a lobby or a search name none.
    template <typename Options> [[nodiscard]] Options withVersion(Options options) const {
        if (options.appVersion.empty()) {
            options.appVersion = appVersion;
        }

        return options;
    }

    std::string appVersion;

    HaylenObject networkObject{};
    platform::NetworkClient network;
    HaylenObject webSocketsObject{};
    platform::WebSocketsClient webSockets;
    HaylenObject platformSocketsObject{};
    platform::SocketsClient platformSockets;
    HaylenObject peerConnectionsObject{};
    platform::PeerConnectionsClient peerConnections;
    HaylenObject webTransportsObject{};
    platform::WebTransportsClient webTransports;
    HaylenObject httpChainObject{};
    HaylenObject typesObject{};
    HaylenObject eventsObject{};
    HaylenObject lifetimesObject{};
    std::unique_ptr<core::NamedRegistry<TransportsProvider, TransportClient>> transports;
    std::unique_ptr<core::NamedRegistry<MatchmakersProvider, MatchmakerClient>> matchmakers;
    std::unique_ptr<core::NamedRegistry<AuthenticatorsProvider, AuthenticatorClient>> authenticators;
    std::unique_ptr<core::NamedRegistry<HttpInterceptorsProvider, HttpInterceptorClient>> httpInterceptors;
    std::unique_ptr<HttpService> httpService;
    std::unique_ptr<SessionsService> sessionsService;
    std::unique_ptr<SocketsService> socketsService;
    std::unique_ptr<LobbiesService> lobbiesService;
    std::unique_ptr<ConnectTokensService> connectTokensService;
    std::unique_ptr<SharedPeers> sharedPeers;
    core::EventsClient events;
    std::uint32_t connectedType = 0;
    std::uint32_t disconnectedType = 0;
    std::uint32_t reconnectingType = 0;
    core::JobSystem* jobs = nullptr;
    std::vector<std::shared_ptr<WebSocket>> sockets;
    std::vector<std::shared_ptr<WebSocket>> pumping;
    std::vector<std::shared_ptr<Socket>> tcpSockets;
    std::vector<std::shared_ptr<Socket>> pumpingTcp;
    std::vector<std::shared_ptr<UdpSocket>> udpSockets;
    std::vector<std::shared_ptr<UdpSocket>> pumpingUdp;
    std::vector<std::shared_ptr<WebTransport>> webTransportConnections;
    std::vector<std::shared_ptr<WebTransport>> pumpingWebTransports;
    std::vector<std::weak_ptr<WebRtcSession>> webRtcSessions;
    std::vector<std::weak_ptr<DirectSession>> directSessions;
    std::vector<std::weak_ptr<WebTransportSession>> webTransportSessions;
    std::vector<std::weak_ptr<WebSocketServer>> webSocketServers;
    std::vector<std::weak_ptr<WebTransportServer>> webTransportServers;
    std::vector<std::weak_ptr<UdpSession>> udpSessions;
    std::vector<std::weak_ptr<Lobby>> lobbies;
    std::vector<std::shared_ptr<LobbyConnection>> lobbyConnections;

    // What hears that its lobby closed as the plugin stops may ask for another connection, which finds none.
    bool stopping = false;
    std::vector<std::weak_ptr<LobbyServer>> lobbyServers;
    std::shared_ptr<PeerWatch> watch;
    core::LiveObjects<StateReplicator> replicators;
};

} // namespace haylen::net
