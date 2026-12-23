#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>

#include "haylen/net/MatchReplay.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

// The peer of a `MatchReplay`, which hears what the recorded one heard and sends nothing. It keeps the replay alive until it is released.
class ReplayPeer final : public PeerProvider {
  public:
    explicit ReplayPeer(std::shared_ptr<MatchReplay> owner) noexcept;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override;

    // Does nothing, since the recording tells when a player left.
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;

    void hear(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);

  private:
    [[nodiscard]] PeerClient::Stats& getLink(std::uint32_t player);

    std::shared_ptr<MatchReplay> replay;
    PeerEvents events;
    std::map<std::uint32_t, PeerClient::Stats> links;
};

} // namespace haylen::net
