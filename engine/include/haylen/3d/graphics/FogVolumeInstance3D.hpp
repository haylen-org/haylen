#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a volume of fog of a render world, which stays valid until the volume is removed, and never names a volume that takes its place later.
struct FogVolumeInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(FogVolumeInstance3D, FogVolumeInstance3D) = default;
};

} // namespace haylen::graphics3d
