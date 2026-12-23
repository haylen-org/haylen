#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

// Writes the recording of a match that a `MatchReplay` plays: a head with the player and its role, then one record for each event with the microseconds since the one before it, and a last one that tells how long the recording took. It keeps no address of a player.
class MatchRecorder final {
  public:
    // What a record tells, as the byte that starts it names it. A message carries its channel in the next byte.
    enum class Record : std::uint8_t { End, Joined, Left, Received, Sent };

    static constexpr std::array<char, 4> kMark{'H', 'Y', 'M', 'R'};
    static constexpr std::uint8_t kVersion = 1;

    // What the head tells of the peer.
    struct Head {
        std::uint32_t localPlayer = 0;
        Peer::Role role = Peer::Role::Member;
        std::uint64_t maxReliableSize = 0;
        std::uint64_t maxUnreliableSize = 0;
    };

    MatchRecorder(double time, std::size_t most) noexcept : maxBytes(most), startTime(time) {}

    // Adds an event that the peer heard at a time, or a message that it sent. Past its most bytes the recording takes nothing more.
    void addEvent(double time, const Peer::Event& event);
    void addSent(double time, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);

    // Ends the recording and returns its bytes. The head comes only now, since a client learns the ID of its player once it joined.
    [[nodiscard]] std::vector<std::byte> finish(double time, const Head& head);

  private:
    // The most bytes of a record besides those of its message.
    static constexpr std::size_t kMaxRecordHead = 32;

    // The most bytes of the head: the mark, the version, the role, the player and the two sizes.
    static constexpr std::size_t kMaxHead = 31;

    // Starts a record, or tells that the recording is full.
    [[nodiscard]] bool begin(Record record, double time, std::size_t size);

    core::ByteWriter writer;
    std::size_t maxBytes = 0;
    double startTime = 0.0;
    std::uint64_t lastTime = 0;
    bool full = false;
};

} // namespace haylen::net
