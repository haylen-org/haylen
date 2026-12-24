#pragma once

#include <cstdint>

#include "haylen/3d/navigation/NavLink3D.hpp"

namespace haylen::navigation3d::recast {

// A link that a navigation mesh holds, with its id, which the polygon of the link carries, and the number of its area.
struct MeshLink3D {
    std::uint32_t id = 0;
    NavLink3D link;
    std::uint8_t area = 1;

    friend bool operator==(const MeshLink3D&, const MeshLink3D&) = default;
};

} // namespace haylen::navigation3d::recast
