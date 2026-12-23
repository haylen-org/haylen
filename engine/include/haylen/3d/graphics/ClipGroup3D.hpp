#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a clip group of a render world, which stays valid until the group is removed, and never names a group that takes its place later or a group of another world.
struct ClipGroup3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    // The number of the groups of the world that made the handle.
    std::uint32_t world = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(ClipGroup3D, ClipGroup3D) = default;
};

} // namespace haylen::graphics3d
