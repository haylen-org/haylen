#pragma once

#include <cstddef>
#include <optional>

#include "haylen/math/Rect2D.hpp"

namespace haylen::navigation2d {

// How a navigation mesh of 2D is built, in the units of the world: the side of its tiles, how many obstacles it holds at once and the part of the world it covers. Each tile builds on its own, so tiles build in parallel and an obstacle rebuilds only the tiles it touches.
struct NavMeshSettings2D {
    float tileSize = 512.0F;
    std::size_t maxObstacles = 256;

    // The part of the world to cover, all the geometry by default.
    std::optional<math::Rect2D> bounds{};

    static constexpr std::size_t kMaxObstacles = 65536;
    static constexpr std::size_t kMaxTiles = 65536;

    // Throws `std::invalid_argument` with a sentence that names the setting for a value that is not finite or out of its range.
    void validate() const;

    friend bool operator==(const NavMeshSettings2D&, const NavMeshSettings2D&) = default;
};

} // namespace haylen::navigation2d
