#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

class LocalPeer;

// A network inside the process that carries the messages of its peers with the latency, the jitter and the loss that its options simulate, so several players run in one process, such as in the tests of a network model. Its clock moves only with `advance`, so the same seed and the same steps deliver the same events on every platform. Its peers keep it alive, and once warmed up it sends, delivers and receives without allocating.
class LocalNetwork final : public std::enable_shared_from_this<LocalNetwork> {
  public:
    struct Options {
        // The seconds that a message takes from one peer to another.
        double latency = 0.0;
        // The most seconds that each message takes on top of the latency, drawn at random.
        double jitter = 0.0;
        // The share of the packets that the network loses, from 0 up to below 1. A lost message of an unreliable channel never arrives, and a lost message of a reliable channel arrives one round trip later for each loss.
        float loss = 0.0F;
        std::uint64_t maxReliableSize = 262144;
        std::uint64_t maxUnreliableSize = 1200;
        std::uint64_t seed = 1;
    };

    // Throws `std::invalid_argument` for options out of their ranges.
    [[nodiscard]] static std::shared_ptr<LocalNetwork> create(const Options& options);

    LocalNetwork(const LocalNetwork&) = delete;
    LocalNetwork& operator=(const LocalNetwork&) = delete;
    ~LocalNetwork();

    // Adds a peer with the next ID, from 1 up. A network holds one server with its clients, which the server must precede, or members. Throws `std::invalid_argument` for a role that the network cannot hold.
    [[nodiscard]] Peer addPeer(Peer::Role role);

    // Moves the clock of the network and hands each peer what arrived meanwhile, in the order it arrived. Throws `std::invalid_argument` for a step that is negative or not finite.
    void advance(double seconds);

    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    friend class LocalPeer;

    // A message, or a join or a leave, on its way to a peer, whose bytes sit in the arena of the packets.
    struct Packet {
        double arrival = 0.0;
        std::uint64_t order = 0;
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        Peer::EventKind kind = Peer::EventKind::Received;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    // What one peer knows of another.
    struct Link {
        // Whether the player sends to the other one, which it does until it hears that the other one left.
        bool reached = false;

        // Whether one of the two ended the connection, which loses every message that has not arrived.
        bool ended = false;
        double orderedArrival = 0.0;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
    };

    // One peer of the network, with the events that arrived for it and the copy of them that a reading walks.
    struct Node {
        Peer::Role role = Peer::Role::Member;
        std::unique_ptr<LocalPeer> provider;
        std::vector<Link> links;
        std::vector<Packet> inbox;
        std::vector<std::byte> inboxBytes;
        std::vector<Packet> reading;
        std::vector<std::byte> readingBytes;
    };

    explicit LocalNetwork(const Options& value);

    [[nodiscard]] static bool reaches(Peer::Role from, Peer::Role to) noexcept;
    [[nodiscard]] Node& getNode(std::uint32_t player);
    [[nodiscard]] Link& getReachedLink(std::uint32_t player, std::uint32_t other);
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;
    void checkRole(Peer::Role role) const;
    void post(std::uint32_t from, std::uint32_t to, Peer::EventKind kind, Peer::Channel channel, std::span<const std::byte> data);
    void send(std::uint32_t from, std::uint32_t to, Peer::Channel channel, std::span<const std::byte> data);
    void receive(std::uint32_t player, core::FunctionRef<void(const Peer::Event&)> visitor);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player, std::uint32_t other);
    void disconnect(std::uint32_t player, std::uint32_t other);
    void endLinks(std::uint32_t player, std::uint32_t other);
    void remove(std::uint32_t player);
    void deliver(const Packet& packet);
    void keepPending();

    Options options;
    math::Random random;
    double time = 0.0;
    std::uint64_t nextOrder = 0;
    std::vector<std::unique_ptr<Node>> nodes;
    std::vector<Packet> packets;
    std::vector<std::byte> packetBytes;
    std::vector<Packet> arrived;
    std::vector<Packet> pending;
    std::vector<std::byte> pendingBytes;
};

} // namespace haylen::net
