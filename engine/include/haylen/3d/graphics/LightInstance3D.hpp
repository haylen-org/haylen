#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a light of a render world, which stays valid until the light is removed, and never names a light that takes its place later.
struct LightInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(LightInstance3D, LightInstance3D) = default;
};

} // namespace haylen::graphics3d
