#pragma once

#include <cstdint>

#include "haylen/2d/navigation/NavLink2D.hpp"

namespace haylen::navigation2d::delaunay {

// A link that a navigation mesh of 2D holds, with its id and the number of its area.
struct MeshLink2D {
    std::uint32_t id = 0;
    NavLink2D link;
    std::uint8_t area = 1;

    friend bool operator==(const MeshLink2D&, const MeshLink2D&) = default;
};

} // namespace haylen::navigation2d::delaunay
