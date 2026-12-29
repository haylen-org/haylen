#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

// The messages, joins and leaves of peers on their way through a simulated network, whose bytes sit in one arena, so a line that warmed up carries them without allocating.
class DelayLine final {
  public:
    // The seconds that an unreliable message waits at most for the ones before it on a network with a bandwidth, as the routers of a real one drop what they cannot hold.
    static constexpr double kMaxQueue = 0.5;

    // What one direction of a connection remembers between its messages.
    struct Track {
        double orderedArrival = 0.0;

        // When the network carried everything that was sent before.
        double free = 0.0;
    };

    struct Packet {
        double arrival = 0.0;
        std::uint64_t order = 0;
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        Peer::EventKind kind = Peer::EventKind::Received;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::size_t offset = 0;
        std::size_t size = 0;

        // Whether a player that leaves may return or one that joins returned.
        bool held = false;
    };

    explicit DelayLine(std::uint64_t seed) noexcept : random(seed) {}

    // Draws when a message sent at a time arrives, or nothing for one that the network loses.
    [[nodiscard]] std::optional<double> schedule(const NetworkConditions& conditions, double time, Peer::Channel channel, std::size_t size, Track& track);

    // Adds a packet, whose place in the arena and order the line sets.
    void add(Packet packet, std::span<const std::byte> data);

    // Takes out every packet that arrived by the time and hands them to the visitor in the order they arrived. The bytes stay valid while the visitor runs, which may add packets, that wait for the next call, and discards none.
    void take(double time, core::FunctionRef<void(const Packet& packet, std::span<const std::byte> data)> visitor);

    // Loses the messages from and to a player, while its joins and leaves stay on their way.
    void discardMessages(std::uint32_t player);

    // Loses everything that is on its way.
    void clear() noexcept;

    [[nodiscard]] bool empty() const noexcept {
        return packets.empty();
    }

  private:
    // Moves the packets that the predicate keeps to the front of the arena that the next call reuses.
    template <typename Predicate> void keep(Predicate predicate);

    math::Random random;
    std::uint64_t nextOrder = 0;
    std::vector<Packet> packets;
    std::vector<std::byte> bytes;
    std::vector<Packet> arrived;
    std::vector<Packet> kept;
    std::vector<std::byte> keptBytes;
};

} // namespace haylen::net
