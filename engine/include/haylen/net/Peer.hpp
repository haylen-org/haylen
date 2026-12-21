#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// A peer of a session of players that this object holds and lets go when it is destroyed. A transport of the engine or of a plugin hands its peers as a `PeerClient`, so matchmaking and the network models reach every transport through this one class.
class Peer final {
  public:
    using Role = PeerClient::Role;
    using Channel = PeerClient::Channel;
    using EventKind = PeerClient::EventKind;
    using Event = PeerClient::Event;
    using Stats = PeerClient::Stats;

    explicit Peer(PeerClient value) noexcept;
    ~Peer();

    Peer(Peer&& other) noexcept;
    Peer& operator=(Peer&& other) noexcept;
    Peer(const Peer&) = delete;
    Peer& operator=(const Peer&) = delete;

    [[nodiscard]] PeerClient getClient() const noexcept {
        return client;
    }

    [[nodiscard]] std::uint32_t getLocalPlayer() const noexcept;
    [[nodiscard]] Role getRole() const noexcept;
    [[nodiscard]] std::uint64_t getMaxMessageSize(Channel channel) const noexcept;
    void send(std::uint32_t player, Channel channel, std::span<const std::byte> data) const;
    [[nodiscard]] Stats getStats(std::uint32_t player) const;
    void disconnect(std::uint32_t player) const;

    // Hands every event that arrived since the last call to the visitor, in the order they arrived, without allocating. The bytes of a message stay valid while the visitor runs, and a visitor that fails reports an engine error and receives nothing more of this call.
    void receive(core::FunctionRef<void(const Event&)> visitor) const;

  private:
    // The visitor of one call of `receive` and whether it failed.
    struct Reading {
        core::FunctionRef<void(const Event&)> visitor;
        bool failed = false;
    };

    static void read(void* user, const void* item);

    PeerClient client;
};

} // namespace haylen::net
