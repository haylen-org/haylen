#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// Places instances, such as grass, rocks or trees, on a terrain by one of its density maps. The world splits into square cells of `spacing` meters, aligned to the origin of the world so tiles side by side agree, and each cell holds at most one instance at a random place within it, which stays only where a draw falls under the density there and the slope is gentle enough. Every cell draws from its own seed, so the same options place the same instances in any region and on every platform.
class TerrainScatter3D final {
  public:
    // The map to read, the side of the cells in meters, the seed, the region on x and z, the whole terrain when absent, the range of the scale, the steepest slope in radians and whether an instance leans with the surface instead of standing up.
    struct Options {
        int map = 0;
        float spacing = 1.0F;
        std::uint64_t seed = 1;
        std::optional<math::Box3D> region{};
        float minScale = 1.0F;
        float maxScale = 1.0F;
        float maxSlope = math::Math::kHalfPi;
        bool alignToNormal = false;
    };

    // An instance on the surface, turned at random around its up axis.
    struct Instance {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float scale = 1.0F;
    };

    static constexpr std::size_t kMaxCells = std::size_t{1} << 24U;

    // Adds the instances of the region to the list. Throws `std::invalid_argument` for a map that the terrain lacks, numbers that are not finite, a spacing or scale that is not above zero, a scale range that runs backwards or a region of more than `kMaxCells` cells.
    static void scatter(const Terrain3D& terrain, const Options& options, std::vector<Instance>& instances);

  private:
    [[nodiscard]] static std::uint64_t getCellSeed(std::uint64_t seed, std::int64_t column, std::int64_t row) noexcept;
    static void check(const Terrain3D& terrain, const Options& options);
};

} // namespace haylen::terrain3d
