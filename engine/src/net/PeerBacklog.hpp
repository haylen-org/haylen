#pragma once

#include <cstdint>
#include <string_view>

namespace haylen::net {

// What a server keeps for a client that does not take its messages, such as one that stopped reading or a stranger who never reads. The memory of a server belongs to every player, so a client whose backlog is full leaves, which raises no error in the code of the server.
class PeerBacklog final {
  public:
    static constexpr std::uint64_t kMaxBytes = std::uint64_t{16} << 20;

    // What the client hears as the reason of its end.
    static constexpr std::string_view kReason = "The client takes no messages.";

    PeerBacklog() = delete;

    [[nodiscard]] static constexpr bool isFull(std::uint64_t waitingBytes) noexcept {
        return waitingBytes > kMaxBytes;
    }

    // Tells the log of the player that leaves.
    static void report(std::uint32_t player);
};

} // namespace haylen::net
