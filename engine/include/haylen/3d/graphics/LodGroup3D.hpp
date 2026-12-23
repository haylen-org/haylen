#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a group of levels of detail of a render world, which stays valid until the group is removed, and never names a group that takes its place later.
struct LodGroup3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(LodGroup3D, LodGroup3D) = default;
};

} // namespace haylen::graphics3d
