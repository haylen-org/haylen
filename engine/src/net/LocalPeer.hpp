#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/PeerProvider.hpp"

namespace haylen::net {

// A peer of a `LocalNetwork`, which forwards every call to the network with its player and keeps the network alive until it is released.
class LocalPeer final : public PeerProvider {
  public:
    LocalPeer(std::shared_ptr<LocalNetwork> owner, std::uint32_t id) noexcept;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override;
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;

  private:
    std::shared_ptr<LocalNetwork> network;
    std::uint32_t player = 0;
};

} // namespace haylen::net
