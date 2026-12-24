#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace haylen::physics3d::jolt {

// The pairs of bodies that never collide, such as the parts of a ragdoll that a joint holds and the links of an articulation with the body that carries it. The contacts of the world ask it on the threads of the step, and the pairs change only between steps, on the thread that steps the world, in a sorted list that a step reads without a lock.
class ContactFilter3D final {
  public:
    // A pair may be listed once for every joint or articulation that keeps it apart.
    void addPair(std::uint64_t first, std::uint64_t second);
    void removePair(std::uint64_t first, std::uint64_t second);

    [[nodiscard]] bool isJoined(std::uint64_t first, std::uint64_t second) const;

  private:
    // A pair of bodies with the lower id first.
    using Pair = std::pair<std::uint64_t, std::uint64_t>;

    [[nodiscard]] static Pair keyOf(std::uint64_t first, std::uint64_t second) noexcept;

    std::vector<Pair> pairs;
};

} // namespace haylen::physics3d::jolt
