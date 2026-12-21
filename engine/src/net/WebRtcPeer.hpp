#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/WebRtcSession.hpp"

namespace haylen::net {

// The peer of a `WebRtcSession`, which forwards every call to the session and keeps the session alive until it is released.
class WebRtcPeer final : public PeerProvider {
  public:
    explicit WebRtcPeer(std::shared_ptr<WebRtcSession> owner) noexcept;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override;
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;

  private:
    std::shared_ptr<WebRtcSession> session;
};

} // namespace haylen::net
