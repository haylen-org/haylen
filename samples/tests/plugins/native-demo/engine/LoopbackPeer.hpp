#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenNet.h>

namespace native_demo_plugin {

class LoopbackTransport;

// A peer of the loopback transport, which hands every message to the peer of the same process that it names, at once and without loss, in place of the network of a store or of a cloud service.
class LoopbackPeer final {
  public:
    static constexpr std::uint64_t kMaxMessageSize = 65536;

    LoopbackPeer(LoopbackTransport& owner, std::uint32_t local, std::uint32_t place) noexcept : transport(owner), player(local), role(place) {}
    LoopbackPeer(const LoopbackPeer&) = delete;
    LoopbackPeer& operator=(const LoopbackPeer&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    [[nodiscard]] std::uint32_t getPlayer() const noexcept {
        return player;
    }

    [[nodiscard]] std::uint32_t getRole() const noexcept {
        return role;
    }

    [[nodiscard]] const std::vector<std::uint32_t>& getReached() const noexcept {
        return reached;
    }

    [[nodiscard]] bool reaches(std::uint32_t other) const noexcept;
    void connect(std::uint32_t other);
    void drop(std::uint32_t other);
    void deliver(std::uint32_t from, std::uint32_t channel, HaylenBytes data);

  private:
    struct Arrival {
        std::uint32_t kind = HAYLEN_NET_PEER_EVENT_KIND_JOINED;
        std::uint32_t player = 0;
        std::uint32_t channel = HAYLEN_NET_PEER_CHANNEL_RELIABLE_ORDERED;
        std::vector<std::byte> data{};
    };

    struct Traffic {
        std::uint64_t sent = 0;
        std::uint64_t received = 0;
    };

    static std::uint32_t getLocalPlayer(void* self) noexcept;
    static std::uint32_t getPeerRole(void* self) noexcept;
    static std::uint64_t getMaxMessageSize(void* self, std::uint32_t channel) noexcept;
    static HaylenResult send(void* self, std::uint32_t other, std::uint32_t channel, HaylenBytes data, HaylenError* error) noexcept;
    static void receive(void* self, HaylenSink events) noexcept;
    static HaylenResult getStats(void* self, std::uint32_t other, HaylenNetPeerStats* result, HaylenError* error) noexcept;
    static HaylenResult disconnect(void* self, std::uint32_t other, HaylenError* error) noexcept;
    static void release(void* self) noexcept;

    HaylenResult sendTo(std::uint32_t other, std::uint32_t channel, HaylenBytes data, HaylenError* error);
    HaylenResult statsOf(std::uint32_t other, HaylenNetPeerStats* result, HaylenError* error) const;
    HaylenResult disconnectFrom(std::uint32_t other, HaylenError* error);

    static const HaylenNetPeerTable kTable;

    LoopbackTransport& transport;
    std::uint32_t player = 0;
    std::uint32_t role = HAYLEN_NET_PEER_ROLE_CLIENT;
    std::vector<std::uint32_t> reached;
    std::map<std::uint32_t, Traffic> traffic;
    std::vector<Arrival> arrivals;
    std::vector<Arrival> reading;
};

} // namespace native_demo_plugin
