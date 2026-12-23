#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a grid of light probes of a render world, which stays valid until the grid is removed, and never names a grid that takes its place later.
struct LightProbeGridInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(LightProbeGridInstance3D, LightProbeGridInstance3D) = default;
};

} // namespace haylen::graphics3d
