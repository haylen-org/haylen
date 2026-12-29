#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Breaks polygons and bodies into pieces along Voronoi cells, such as a crate hit by a rocket or glass hit by a stone.
class Fracture2D final {
  public:
    static constexpr int kMaxPieces = 1024;
    // The cells grow around random points inside the shape, which gather around the impact point when there is one. Pieces smaller than `minPieceArea` are dropped.
    struct Options {
        int pieces = 8;
        std::optional<math::Vec2> impact{};
        std::uint64_t seed = 0;
        float minPieceArea = 4.0F;
    };

    // Splits a shape, given as outlines like `math::Polygon2D` takes them, into pieces that together cover it. Each piece is a shape of its own. Throws `std::invalid_argument` when `pieces` is below 1.
    [[nodiscard]] static std::vector<std::vector<std::vector<math::Vec2>>> splitPolygon(std::span<const std::vector<math::Vec2>> shape, const Options& options);

    // Replaces a body with one body per piece of its polygon shapes, which keep its type, material, filter, motion, events and flags, such as whether it is a sensor or off, and returns the new bodies. The sensor parts of a solid body leave with it. Slivers thinner than the simulation of the world holds are left out, and a body without polygon shapes or with nothing but slivers stays as it is and gives no pieces. The impact point is in world units. Throws `std::logic_error` when the body was destroyed.
    static std::vector<Body2D> fracture(Body2D body, const Options& options);
};

} // namespace haylen::physics2d
