#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/WebTransportServer.hpp"

namespace haylen::net {

// The peer of a `WebTransportServer`, which forwards every call to the server and keeps the server alive until it is released.
class WebTransportServerPeer final : public PeerProvider {
  public:
    explicit WebTransportServerPeer(std::shared_ptr<WebTransportServer> owner) noexcept;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override;
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;

  private:
    std::shared_ptr<WebTransportServer> server;
};

} // namespace haylen::net
