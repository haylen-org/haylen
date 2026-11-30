#pragma once

#include <cstdint>

namespace haylen::graphics3d {

// The handle of a mesh instance of a render world, which stays valid until the instance is removed, and never names an instance that takes its place later.
struct MeshInstance3D {
    std::uint32_t slot = 0;
    std::uint32_t generation = 0;

    [[nodiscard]] bool isValid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(MeshInstance3D, MeshInstance3D) = default;
};

} // namespace haylen::graphics3d
