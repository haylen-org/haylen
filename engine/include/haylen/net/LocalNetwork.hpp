#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

class DelayLine;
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
        // The bytes of messages that each player sends to another in a second, or 0 for no limit. Messages wait for the ones before them, and an unreliable message that would wait more than half a second is lost.
        std::uint64_t bandwidth = 0;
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

    struct Link;
    struct Node;

    explicit LocalNetwork(const Options& value);

    [[nodiscard]] static bool reaches(Peer::Role from, Peer::Role to) noexcept;
    [[nodiscard]] Node& getNode(std::uint32_t player);
    [[nodiscard]] Link& getReachedLink(std::uint32_t player, std::uint32_t other);
    [[nodiscard]] Peer::Role getRole(std::uint32_t player);
    [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) const noexcept;
    void checkRole(Peer::Role role) const;
    // Sends a join or a leave on its way, which arrives one latency later.
    void post(std::uint32_t from, std::uint32_t to, Peer::EventKind kind);
    void send(std::uint32_t from, std::uint32_t to, Peer::Channel channel, std::span<const std::byte> data);
    void receive(std::uint32_t player, HaylenSink events);
    [[nodiscard]] Peer::Stats getStats(std::uint32_t player, std::uint32_t other);
    void disconnect(std::uint32_t player, std::uint32_t other);
    void endLinks(std::uint32_t player, std::uint32_t other);
    void remove(std::uint32_t player);
    void deliver(std::uint32_t from, std::uint32_t to, Peer::EventKind kind, Peer::Channel channel, std::span<const std::byte> data);

    Options options;
    NetworkConditions conditions;
    double time = 0.0;
    std::vector<std::unique_ptr<Node>> nodes;
    std::unique_ptr<DelayLine> line;
};

} // namespace haylen::net
