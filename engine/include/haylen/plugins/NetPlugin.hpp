#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/platform/NetworkClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"

namespace haylen::core {
class EventBus;
}

namespace haylen::plugins {

// Opens WebSockets and TCP sockets and delivers their events at the start of every frame. The plugin keeps each socket alive until it closes, so an app can hold on to its listeners alone, and it closes whatever is still open when the app stops. Every socket publishes `webSocketConnected`, `webSocketDisconnected` and `webSocketReconnecting` on the event bus with its address.
// The plugin reads `haylen.platform.Network` where the platform provides it: the failures of every socket end with the sentence that the platform reports while the project of the app lacks what network access needs, and a socket that the platform blocked, such as one that Local Network Protection of Android drops, fails with the reason the platform gives. Its WebSockets connect through `haylen.platform.WebSockets` where the platform provides it, such as the page of a browser.
// A plugin that replaces the network of the engine derives from it and provides its service under an id of its own.
class NetPlugin : public core::Plugin {
  public:
    // The events of the sockets, which carry the address of the socket, valid while the event is delivered, and which the plugin registers when it starts.
    struct WebSocketConnected {
        std::string_view url;
        std::string_view protocol;

        static void describe(core::TypeBuilder<WebSocketConnected>& type) {
            type.name("WebSocketConnected").category(core::TypeDescriptor::Category::Event).field<&WebSocketConnected::url>("url").field<&WebSocketConnected::protocol>("protocol");
        }
    };
    struct WebSocketDisconnected {
        std::string_view url;
        int code = 0;
        std::string_view reason;

        static void describe(core::TypeBuilder<WebSocketDisconnected>& type) {
            type.name("WebSocketDisconnected").category(core::TypeDescriptor::Category::Event).field<&WebSocketDisconnected::url>("url").field<&WebSocketDisconnected::code>("code").field<&WebSocketDisconnected::reason>("reason");
        }
    };

    // The delay before the next attempt is in seconds.
    struct WebSocketReconnecting {
        std::string_view url;
        int attempt = 0;
        float delay = 0.0F;

        static void describe(core::TypeBuilder<WebSocketReconnecting>& type) {
            type.name("WebSocketReconnecting").category(core::TypeDescriptor::Category::Event).field<&WebSocketReconnecting::url>("url").field<&WebSocketReconnecting::attempt>("attempt").field<&WebSocketReconnecting::delay>("delay");
        }
    };

    static constexpr std::string_view kService = "haylen.net.Net";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    [[nodiscard]] std::shared_ptr<net::WebSocket> connectWebSocket(std::string url, net::WebSocket::Options options = {});
    [[nodiscard]] std::shared_ptr<net::Socket> connectSocket(std::string host, int port, net::Socket::Options options = {});

    // Counts the WebSockets and the TCP sockets that have not closed yet.
    [[nodiscard]] std::size_t getOpenSocketCount() const noexcept {
        return sockets.size() + tcpSockets.size();
    }

  private:
    // A socket with bytes that wait to be written keeps an app that redraws on change updating, so code that sends as fast as the connection carries sees the count fall.
    [[nodiscard]] bool isMoving() const;

    void publishEvents(net::WebSocket& socket);

    HaylenObject networkObject{};
    platform::NetworkClient network;
    HaylenObject webSocketsObject{};
    platform::WebSocketsClient webSockets;
    core::EventBus* events = nullptr;
    core::JobSystem* jobs = nullptr;
    std::vector<std::shared_ptr<net::WebSocket>> sockets;
    std::vector<std::shared_ptr<net::WebSocket>> pumping;
    std::vector<std::shared_ptr<net::Socket>> tcpSockets;
    std::vector<std::shared_ptr<net::Socket>> pumpingTcp;
};

} // namespace haylen::plugins
