#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of an occluder of a render world, which stays valid until the occluder is removed, and never names an occluder that takes its place later.
struct OccluderInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(OccluderInstance3D, OccluderInstance3D) = default;
};

} // namespace haylen::graphics3d
