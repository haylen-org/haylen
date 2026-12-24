#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/SocketsProvider.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::net {

class NetPlugin;

// The service `haylen.net.Sockets`, which opens the WebSockets, the TCP connections and the UDP sockets of plugins of every language through the network plugin, as an app opens its own, and counts those of the app too.
class SocketsService final : public SocketsProvider {
  public:
    explicit SocketsService(NetPlugin& owner) noexcept;
    ~SocketsService() override;

    // Lets go of the sockets that a plugin never released, which the stop of the network plugin needs.
    void stop() noexcept;

    [[nodiscard]] WebSocketClient connectWebSocket(std::string_view url, const SocketsClient::WebSocketOptions& options, HaylenCallback events) override;
    [[nodiscard]] SocketClient connectSocket(std::string_view host, std::uint32_t port, const SocketsClient::SocketOptions& options, HaylenCallback events) override;
    [[nodiscard]] UdpSocketClient openUdpSocket(const SocketsClient::UdpSocketOptions& options, HaylenCallback events) override;
    [[nodiscard]] std::uint64_t getOpenSocketCount() noexcept override;

  private:
    // The callback of the one who opened a socket, which the listeners of the socket reach only while its object lives. A callback that releases the object keeps itself until it returns.
    using Listener = std::weak_ptr<const core::ContractCallback>;

    class Held;
    class HeldWebSocket;
    class HeldSocket;
    class HeldUdpSocket;

    template <typename Event> static void report(const Listener& listener, const Event& event);

    void release(const Held& socket) noexcept;

    NetPlugin& plugin;
    std::vector<std::unique_ptr<Held>> sockets;
};

} // namespace haylen::net
