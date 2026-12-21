#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/SocketsProvider.hpp"
#include "haylen/net/UdpSession.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/net/WebRtcSession.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketServer.hpp"
#include "haylen/net/WebTransportServer.hpp"
#include "haylen/net/WebTransportSession.hpp"
#include "haylen/platform/NetworkClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::net {

// Opens WebSockets, TCP sockets and UDP sockets and delivers their events at the start of every frame. The plugin keeps each socket alive until it closes, so an app can hold on to its listeners alone, and it closes whatever is still open when the app stops. Every socket publishes the events `WebSocketConnected`, `WebSocketDisconnected` and `WebSocketReconnecting` of `SocketsClient` with its address, and plugins of every language count the sockets through `haylen.net.Sockets`.
// The plugin ends the connections of its WebSocket and WebTransport servers and its UDP sessions when the app stops, and an app that redraws on change updates once something reached one of them.
// The plugin reads `haylen.platform.Network` where the platform provides it: the failures of every socket end with the sentence that the platform reports while the project of the app lacks what network access needs, and a socket that the platform blocked, such as one that Local Network Protection of Android drops, fails with the reason the platform gives. Its WebSockets connect through `haylen.platform.WebSockets` where the platform provides it, such as the page of a browser. Its WebRTC sessions connect through `haylen.platform.PeerConnections` and its WebTransport sessions through `haylen.platform.WebTransports`, and an app that redraws on change updates once something reached one of them.
// A plugin that replaces the network of the engine derives from it and provides its service under an id of its own.
class NetPlugin : public core::Plugin, public SocketsProvider {
  public:
    static constexpr std::string_view kService = "haylen.net.Net";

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

    // Reaches the fallback address of the options over a WebSocket of the plugin where the platform has no WebTransport client. Throws `core::ContractError` with `unsupported` on a platform without a WebTransport client where the options name no fallback address.
    [[nodiscard]] std::shared_ptr<WebTransportSession> createWebTransportSession(WebTransportSession::Options options);

    // Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<WebSocketServer> createWebSocketServer(const WebSocketServer::Options& options);

    // Makes a WebTransport server that the plugin pumps at the start of every frame and flushes at its end. Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<WebTransportServer> createWebTransportServer(WebTransportServer::Options options);

    // Makes a UDP session that the plugin updates at the start of every frame and flushes at its end, with the clock of the plugin. Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] std::shared_ptr<UdpSession> createUdpSession(UdpSession::Options options);

    [[nodiscard]] std::uint64_t getOpenSocketCount() noexcept override {
        return sockets.size() + tcpSockets.size();
    }

  private:
    // A socket with bytes that wait to be written keeps an app that redraws on change updating, so code that sends as fast as the connection carries sees the count fall.
    [[nodiscard]] bool isMoving() const;

    // The seconds of the steady clock that the UDP sessions measure their connections with.
    [[nodiscard]] static double getTime() noexcept;

    // Whether one of the WebRTC, WebTransport or UDP sessions or the WebSocket or WebTransport servers of the app has events that its app has not read yet, which forgets the ones that the app let go.
    [[nodiscard]] bool hasSessionEvents();

    void publishEvents(WebSocket& socket);

    HaylenObject networkObject{};
    platform::NetworkClient network;
    HaylenObject webSocketsObject{};
    platform::WebSocketsClient webSockets;
    HaylenObject peerConnectionsObject{};
    platform::PeerConnectionsClient peerConnections;
    HaylenObject webTransportsObject{};
    platform::WebTransportsClient webTransports;
    HaylenObject typesObject{};
    HaylenObject eventsObject{};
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
    std::vector<std::weak_ptr<WebRtcSession>> webRtcSessions;
    std::vector<std::weak_ptr<WebTransportSession>> webTransportSessions;
    std::vector<std::weak_ptr<WebSocketServer>> webSocketServers;
    std::vector<std::weak_ptr<WebTransportServer>> webTransportServers;
    std::vector<std::weak_ptr<UdpSession>> udpSessions;
};

} // namespace haylen::net
