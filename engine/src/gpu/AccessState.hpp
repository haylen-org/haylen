#pragma once

#include "gpu/Accesses.hpp"

namespace haylen::gpu {

// The state of a buffer or a mip level of a storage image between the commands of a device: the accesses of the last write that later commands may not see yet, the accesses that see it already and the reads since it. Each use asks the state for the barrier that it needs, so a read waits for a write only once for each kind of access, a write waits for the reads and the write before it, and two reads need nothing. A device that cannot place a barrier where a command reads, such as Vulkan inside a pass, publishes a write to every read that may follow when the command that wrote ends.
class AccessState final {
  public:
    // The accesses whose work a use waits for and the accesses of that use, empty when the use needs no barrier.
    struct Barrier {
        Accesses before{};
        Accesses after{};

        [[nodiscard]] constexpr bool isEmpty() const noexcept {
            return before.isEmpty();
        }

        // Joins another barrier into this one, so a device places the barriers of several uses at once.
        constexpr void merge(const Barrier& other) noexcept {
            before = before | other.before;
            after = after | other.after;
        }

        friend constexpr bool operator==(const Barrier&, const Barrier&) = default;
    };

    [[nodiscard]] Barrier read(Accesses access) noexcept;
    [[nodiscard]] Barrier write(Accesses access) noexcept;

    // Makes the last write visible to the reads ahead, and returns the barrier that does it, empty without a write that they do not see yet.
    [[nodiscard]] Barrier publish(Accesses reads) noexcept;

    // Whether a write happened since the last barrier that made it visible to every read that followed.
    [[nodiscard]] bool isWritten() const noexcept {
        return !writer.isEmpty();
    }

  private:
    Accesses writer{};
    Accesses visible{};
    Accesses readers{};
};

} // namespace haylen::gpu
