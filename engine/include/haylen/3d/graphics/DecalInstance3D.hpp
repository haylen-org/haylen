#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a decal of a render world, which stays valid until the decal is removed, and never names a decal that takes its place later.
struct DecalInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(DecalInstance3D, DecalInstance3D) = default;
};

} // namespace haylen::graphics3d
