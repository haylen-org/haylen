#pragma once

#include <cstdint>
#include <vector>

namespace haylen::physics3d::jolt {

// The pairs of bodies that never collide, such as the parts of a ragdoll that a joint holds and the links of an articulation with the body that carries it. The contacts of the world ask it on the threads of the step, and the pairs change only between steps, on the thread that steps the world, in a sorted list that a step reads without a lock.
class ContactFilter final {
  public:
    // A pair may be listed once for every joint or articulation that keeps it apart.
    void addPair(std::uint32_t first, std::uint32_t second);
    void removePair(std::uint32_t first, std::uint32_t second);

    [[nodiscard]] bool isJoined(std::uint32_t first, std::uint32_t second) const;

  private:
    [[nodiscard]] static std::uint64_t keyOf(std::uint32_t first, std::uint32_t second) noexcept;

    std::vector<std::uint64_t> pairs;
};

} // namespace haylen::physics3d::jolt
