#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a reflection probe of a render world, which stays valid until the probe is removed, and never names a probe that takes its place later.
struct ReflectionProbeInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(ReflectionProbeInstance3D, ReflectionProbeInstance3D) = default;
};

} // namespace haylen::graphics3d
