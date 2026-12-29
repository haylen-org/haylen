#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

class PeerEvents;
class ReplayPeer;

// Plays the recording of a match that a `PeerWatch` made: it hands a peer the joins, the leaves and the messages that the recorded peer heard, at the same times, so the code of a match runs again without a network. Its clock moves only with `advance`, so a replay plays slower, faster or step by step. What the app sends meanwhile goes nowhere, and `receiveSent` hands over what the recorded peer sent, such as the input of the player who recorded a match with rollback.
class MatchReplay final : public std::enable_shared_from_this<MatchReplay> {
  public:
    // A message that the recorded peer sent.
    struct Sent {
        std::uint32_t player = 0;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::span<const std::byte> data{};
    };

    // The longest recording that a replay plays, in seconds.
    static constexpr double kMaxLength = 7.0 * 24.0 * 3600.0;

    // Reads a recording. Throws the failure `Failure::Code::BadData` for bytes that are no recording or that are damaged, and `Failure::Code::VersionMismatch` for a recording of another version of its format.
    [[nodiscard]] static std::shared_ptr<MatchReplay> create(std::vector<std::byte> recording);

    MatchReplay(const MatchReplay&) = delete;
    MatchReplay& operator=(const MatchReplay&) = delete;
    ~MatchReplay();

    // Adds the peer that plays the part of the recorded one, with its ID and its role, and starts the replay from its beginning. A replay holds one peer at a time and throws `std::logic_error` for another.
    [[nodiscard]] Peer addPeer();

    // Moves the clock and hands the peer what the recorded one heard meanwhile. Throws `std::invalid_argument` for a step that is negative or not finite, and `std::logic_error` without a peer.
    void advance(double seconds);

    // Hands every message that the recorded peer sent since the last call to the visitor, whose bytes stay valid while the replay lives.
    void receiveSent(core::FunctionRef<void(const Sent& message)> visitor);

    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // The seconds that the recording took.
    [[nodiscard]] double getDuration() const noexcept {
        return duration;
    }

    [[nodiscard]] bool isFinished() const noexcept {
        return time >= duration;
    }

  private:
    friend class ReplayPeer;

    // An event of the recording, whose bytes lie in it.
    struct Entry {
        double time = 0.0;
        std::uint32_t player = 0;
        Peer::EventKind kind = Peer::EventKind::Received;
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        bool sent = false;
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    explicit MatchReplay(std::vector<std::byte> recording);

    void read();
    [[noreturn]] static void refuse();
    [[nodiscard]] std::span<const std::byte> getData(const Entry& entry) const noexcept;

    std::vector<std::byte> bytes;
    std::vector<Entry> entries;
    std::uint32_t localPlayer = 0;
    Peer::Role role = Peer::Role::Member;
    std::uint64_t maxReliableSize = 0;
    std::uint64_t maxUnreliableSize = 0;
    double time = 0.0;
    double duration = 0.0;

    // The entries that the clock reached and the ones whose sent messages the app read.
    std::size_t played = 0;
    std::size_t readSent = 0;
    std::unique_ptr<ReplayPeer> peer;
};

} // namespace haylen::net
