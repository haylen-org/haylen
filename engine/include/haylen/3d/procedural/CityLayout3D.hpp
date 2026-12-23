#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// The streets, the blocks between them and the lots of the blocks that a city grows on, in meters on the ground, where the `x` of a point is `x` in the world and its `y` is `z`. Every outline is convex, and none of the streets, the blocks and the lots of a block overlaps another of its kind. `BuildingMesher3D` raises a building on a lot.
struct CityLayout3D {
    // A straight street from one end of its middle line to the other. Its outline has a corner also where another street meets it.
    struct Street {
        math::Vec2 from{};
        math::Vec2 to{};
        float width = 0.0F;
        std::vector<math::Vec2> outline{};
    };

    // The land between the streets, which the outline holds with its sidewalk, and the yard is what the sidewalk leaves for the lots.
    struct Block {
        std::vector<math::Vec2> outline{};
        std::vector<math::Vec2> yard{};
    };

    // A piece of the yard of a block. Its front, the longest of its sides on the sidewalk, runs from the corner of its number to the next one.
    struct Lot {
        std::vector<math::Vec2> outline{};
        std::uint32_t block = 0;
        std::uint32_t front = 0;
    };

    // The outline of the city is convex and its sides count as sides of streets, so cities that share a side join along it. Streets cut the city until every block is at most as large as the block area, and lots cut the yards in the same way, where every piece draws an area of its own that is smaller by up to the variation. The first cuts, as many levels of them as `avenues` says, are avenues. An irregularity of 0 cuts in the middle and at right angles, and 1 cuts up to a quarter of the length away from it and turns the streets by up to 0.35 radians. No side of the rectangle around a lot is shorter than the smallest lot width, and the front of every lot is at least as wide, so a lot that no cut fits stays larger than the lot area, and a yard too narrow for a lot stays without one.
    struct Options {
        std::span<const math::Vec2> outline{};
        float blockArea = 9000.0F;
        float streetWidth = 9.0F;
        float avenueWidth = 18.0F;
        int avenues = 1;
        float sidewalk = 3.0F;
        float lotArea = 600.0F;
        float minLotWidth = 10.0F;
        float variation = 0.4F;
        float irregularity = 0.3F;
    };

    // The height of the curb that lifts the sidewalks and the yards over the streets.
    struct GroundOptions {
        float curb = 0.15F;
    };

    static constexpr float kMaxCoordinate = 8192.0F;
    static constexpr std::size_t kMaxCorners = 256;
    static constexpr int kMaxAvenues = 16;
    static constexpr std::size_t kMaxLots = 262144;

    std::vector<Street> streets{};
    std::vector<Block> blocks{};
    std::vector<Lot> lots{};

    // Throws `std::invalid_argument` for an outline that is not convex, holds more than `kMaxCorners` corners or reaches past `kMaxCoordinate`, options out of their range, or more than `kMaxLots` blocks and lots.
    [[nodiscard]] static CityLayout3D plan(const Options& options, math::Random& random);

    // Builds the ground of the city with the streets as the group of material 0, the sidewalks with their curbs as material 1 and the yards as material 2. The texture coordinates of a street go across it from 0 to 1 and along it by its width, and the others count meters. Throws `std::invalid_argument` for a curb that is negative or not finite.
    [[nodiscard]] Geometry3D buildGround(const GroundOptions& options) const;

  private:
    class Planner;
    class GroundBuilder;

    static void check(const Options& options);
};

} // namespace haylen::procedural3d
